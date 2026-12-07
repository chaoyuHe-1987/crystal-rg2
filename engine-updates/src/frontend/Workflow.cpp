#include "Workflow.h"
#include "Metrics.h"
#include "../AtomNet/AtomNet.h"
#include "../Comman/Extlib.h"
#include "../RG2_version.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
namespace rg2 {
void (*uiPoll)()=nullptr;
void pollUi() { if(uiPoll) uiPoll(); }
#include "Schema.inc"
Workflow &workflow() { static Workflow value; return value; }
void resetWorkflow() { workflow()=Workflow{}; }
std::string trim(std::string s) {
    auto a=s.find_first_not_of(" \t\r\n");
    return a==std::string::npos ? "" : s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
std::string firstWord(const std::string &s) { std::istringstream in(s); std::string word; in>>word; return word; }
std::vector<std::string> splitCommands(const std::string &s) {
    std::vector<std::string> result; std::string part; char quote=0;
    for(char c:s) {
        if(quote) { part+=c; if(c==quote) quote=0; }
        else if(c=='\'' || c=='"') { quote=c; part+=c; }
        else if(c=='#') break;
        else if(c==';') { if(!trim(part).empty()) result.push_back(trim(part)); part.clear(); }
        else part+=c;
    }
    if(quote) throw std::runtime_error("unclosed quote");
    if(!trim(part).empty()) result.push_back(trim(part));
    return result;
}
std::vector<std::string> tokens(const std::string &s) {
    std::vector<std::string> result; std::string part; char quote=0; bool active=false;
    for(char c:s) {
        if(quote) { if(c==quote) quote=0; else part+=c; active=true; }
        else if(c=='\'' || c=='"') { quote=c; active=true; }
        else if(std::isspace(static_cast<unsigned char>(c))) { if(active) result.push_back(part); part.clear(); active=false; }
        else { part+=c; active=true; }
    }
    if(quote) throw std::runtime_error("unclosed quote");
    if(active) result.push_back(part);
    return result;
}
static bool finiteNumber(const std::string &s) {
    char *end=nullptr; double v=strtod(s.c_str(),&end);
    return end!=s.c_str() && !*end && std::isfinite(v);
}
int validateCommands(const std::string &text, std::string &why, bool inWorkflow) {
    try {
        for(const auto &line:splitCommands(text)) {
            if(line.size()>=AN_CMD_MAXLEN) { why="command exceeds 1023 bytes"; return 1; }
            const auto t=tokens(expandCommandTypes(line)); if(t.empty() || isAtomEditHelp(t)) continue; const auto &c=t[0];
            if(!knownCommands.count(c)) { why="unknown command: "+c; return 1; }
            if(c=="addc" || c=="addtocycle") { why=c+" has no implementation"; return 1; }
            if(inWorkflow && (c=="start" || c=="step" || c=="step1" || c=="exit" || c=="loadseed")) {
                why="recursive search/exit command is not allowed in a workflow: "+c; return 1;
            }
            static const std::map<std::string,std::pair<int,int>> arities={
                {"clearbonds",{0,0}},{"accept",{0,0}},{"randnet",{0,0}},{"makep1",{0,0}},{"unlink",{0,0}},
                {"link",{0,2}},{"linknear",{0,0}},{"relax",{0,1}},{"randpos",{0,1}},
                {"checkcell",{0,1}},{"checknet",{0,1}},{"checkbond",{0,1}},{"checknew",{0,1}},
                {"checkall",{0,1}},{"scell",{3,3}},{"setlatt",{6,6}},{"rlatt",{9,9}},
                {"load",{1,1}},{"save",{0,1}},{"loadlib",{0,1}},{"setgid",{1,1}},
                {"add",{0,5}},{"adda",{2,5}},{"addtoatom",{2,5}},
                {"elesub",{2,16}},{"addb",{3,5}},{"addtobond",{3,5}}, {"log",{1,100}},{"sys",{1,100}}
            };
            auto a=arities.find(c);
            if(a!=arities.end() && (int(t.size())-1<a->second.first || int(t.size())-1>a->second.second)) {
                why="wrong number of arguments for "+c; return 1;
            }
            static const std::set<std::string> numeric={"link","relax","randpos","checkcell","checknet","checkbond","checknew","checkall","scell","setlatt","rlatt","setgid"};
            if(numeric.count(c)) for(size_t i=1;i<t.size();++i) if(!finiteNumber(t[i])) { why="invalid number: "+t[i]; return 1; }
            if(c=="scell") for(size_t i=1;i<t.size();++i) if(std::stod(t[i])<1 || std::stod(t[i])!=std::floor(std::stod(t[i])) || std::stod(t[i])>1000) { why="scell needs positive integer factors <= 1000"; return 1; }
            if(c=="add") {
                if(t.size()==3 || t.size()==4) {why="add needs all three coordinates when coordinates are supplied";return 1;}
                for(size_t i=2;i<std::min(t.size(),size_t(5));++i) if(!finiteNumber(t[i])) {why="invalid add coordinate";return 1;}
            }
            if(c=="adda" || c=="addtoatom") for(size_t i=3;i<t.size();++i) if(!finiteNumber(t[i])) {why="invalid atom displacement";return 1;}
            if(c=="addb" || c=="addtobond") {
                if(t.size()>4 && t[4]!="-nd" && !finiteNumber(t[4])) {why="invalid addb ratio";return 1;}
                if(t.size()>5 && (t[4]=="-nd" || t[5]!="-nd")) {why="addb accepts only a ratio and optional -nd";return 1;}
            }
            if(c=="elesub") {
                size_t end=t.size();if(end>3 && t.back()=="-sd")--end;
                if(end>3 && !finiteNumber(t[3])) {why="invalid substitution ratio";return 1;}
                if(end>size_t(MAXLINK+4)) {why="too many substitution neighbors";return 1;}
                for(size_t i=4;i<end;++i) {
                    if(!finiteNumber(t[i]) || std::stod(t[i])!=std::floor(std::stod(t[i])) || std::stod(t[i])<1 || std::stod(t[i])>=ESN) {
                        if(end==5 && t[4]=="-1") continue;
                        why="invalid substitution neighbor ID";return 1;
                    }
                }
                if(end>4 && t[1]=="-1" && t[4]!="-1") {why="a neighbor filter requires an explicit source type";return 1;}
            }
            if(c=="setlatt") {
                for(int i=1;i<=3;++i) if(std::stod(t[i])<=0) {why="cell lengths must be positive";return 1;}
                for(int i=4;i<=6;++i) if(std::stod(t[i])<=0 || std::stod(t[i])>=180) {why="cell angles must be in (0,180)";return 1;}
                double x=std::cos(std::stod(t[4])*PI/180),y=std::cos(std::stod(t[5])*PI/180),z=std::cos(std::stod(t[6])*PI/180);
                if(1-x*x-y*y-z*z+2*x*y*z<=1e-10) {why="singular or impossible lattice angles";return 1;}
            }
            if(c=="set" && t.size()<2) { why="set needs a parameter and its value"; return 1; }
            if(inWorkflow && c=="set" && applySetting(trim(line.substr(3)),"<workflow preflight>",1,false)!=AN_CMD_NORMAL) {why="invalid setting in workflow";return 1;}
        }
    } catch(const std::exception &e) { why=e.what(); return 1; }
    return 0;
}
int loadWorkflow(const std::string &filename, bool strict) {
    std::ifstream file(filename); if(!file) { std::cerr<<filename<<": cannot open workflow\n"; return AN_CMD_ERROR; }
    Workflow next; for(const auto &s:workflow().init) if(s.stage=="INITCMD")next.init.push_back(s); next.enabled=true; next.strict=strict; next.trace=workflow().trace;
    std::string phase="search", stage="search", line; int number=0;
    try {
        while(std::getline(file,line)) {
            ++number;
            if(number==1 && line.compare(0,3,"\xEF\xBB\xBF")==0) line.erase(0,3);
            for(auto cmd:splitCommands(line)) {
                if(cmd.front()=='[' && cmd.back()==']') {
                    phase=cmd.substr(1,cmd.size()-2); stage=phase;
                    if(phase!="init" && phase!="search" && phase!="finalize") throw std::runtime_error("section must be [init], [search] or [finalize]");
                    continue;
                }
                if(cmd.rfind("@stage ",0)==0) { stage=trim(cmd.substr(7)); continue; }
                std::string why;
                if(validateCommands(cmd,why,true)) throw std::runtime_error(why);
                auto t=tokens(cmd);
                if(t[0]=="load" || t[0]=="save" || t[0]=="loadlib") {
                    if(t.size()==2) {
                        std::filesystem::path p=t[1];
                        if(p.is_relative()) p=std::filesystem::path(filename).parent_path()/p;
                        cmd=t[0]+" \""+p.lexically_normal().string()+"\"";
                    }
                }
                Step step; step.command=cmd; step.source=filename; step.line=number; step.stage=stage;
                (phase=="init" ? next.init : phase=="search" ? next.search : next.finalize).push_back(step);
            }
        }
        workflow()=std::move(next);
        return validateWorkflow();
    } catch(const std::exception &e) { std::cerr<<filename<<":"<<number<<": "<<e.what()<<"\n"; return AN_CMD_ERROR; }
}
int validateWorkflow() {
    if(!workflow().enabled) return AN_CMD_NORMAL;
    if(workflow().search.empty()) { std::cerr<<"Workflow [search] is empty\n"; return AN_CMD_ERROR; }
    for(auto *phase:{&workflow().init,&workflow().search,&workflow().finalize}) {
        for(size_t i=0;i<phase->size();++i) {
            const auto &s=(*phase)[i]; std::string why; auto c=firstWord(s.command);
            if(validateCommands(s.command,why,true)) { std::cerr<<s.source<<":"<<s.line<<": "<<why<<"\n"; return AN_CMD_ERROR; }
            if(workflow().strict && c=="output") { std::cerr<<s.source<<":"<<s.line<<": use accept for validated, mapped, deduplicated output; use save for an explicit intermediate snapshot\n"; return AN_CMD_ERROR; }
            if(c=="accept" && (phase!=&workflow().search || i+1!=phase->size())) { std::cerr<<s.source<<":"<<s.line<<": accept must be the last command of [search]\n"; return AN_CMD_ERROR; }
        }
    }
    return AN_CMD_NORMAL;
}
int runCommands(AN_NET *net, const std::string &commands) {
    std::string why;
    if(validateCommands(commands,why)) { std::cerr<<why<<"\n"; return AN_CMD_ERROR; }
    for(const auto &cmd:splitCommands(commands)) {
        int result=AN_cmd(net,cmd.c_str());
        if(result==AN_CMD_HELP) continue;
        if(result!=AN_CMD_NORMAL) { if(result!=AN_CMD_EXIT) std::cerr<<"Command stopped ("<<result<<"): "<<cmd<<"\n"; return result; }
    }
    return AN_CMD_NORMAL;
}
static long netAtStart=0,foundAtStart=0;
int runPhase(std::vector<Step> &steps, AN_NET *net, bool searchPhase) {
    if(searchPhase) { netAtStart=search_netn; foundAtStart=search_foundn; }
    for(auto &s:steps) {
        pollUi();
        if(isStop) return AN_CMD_FAILED;
        if(workflow().trace) std::cout<<"[workflow] "<<s.source<<":"<<s.line<<" ["<<s.stage<<"] "<<s.command<<"\n";
        auto start=std::chrono::steady_clock::now();
        int result=AN_cmd(net,s.command.c_str());
        s.seconds+=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(); ++s.calls;
        if(result==AN_CMD_NORMAL || result==AN_CMD_HELP) { ++s.passed; continue; }
        if(result==AN_CMD_FAILED) ++s.rejected; else ++s.errors;
        if(result!=AN_CMD_FAILED || !searchPhase || workflow().trace)
            std::cerr<<s.source<<":"<<s.line<<": "<<(result==AN_CMD_FAILED ? "candidate rejected" : "command error")<<" at ["<<s.stage<<"] "<<s.command<<"\n";
        return result==AN_CMD_FAILED ? AN_CMD_FAILED : AN_CMD_ERROR;
    }
    return AN_CMD_NORMAL;
}
int acceptCandidate(AN_NET *net) {
    if(!net || !net->nn) return AN_CMD_FAILED;
    int r;
    for(auto check:{AN_checkanum,AN_checkdens,AN_checkrat,AN_checkbondsym,AN_checksatu,AN_checkDimen,AN_checkring})
        if((r=check(net,ISHOWDETAIL))!=AN_CMD_NORMAL) return r;
    if(search_netn==netAtStart) ++search_netn;
    if((r=AN_checkbond(net,ISHOWDETAIL))!=AN_CMD_NORMAL) return r;
    if(search_foundn==foundAtStart) ++search_foundn;
    std::unique_ptr<AN_NET,decltype(&AN_free)> copy(AN_dup(net),AN_free);
    copy->libid=0; copy->sname[0]=0; AN_clearcmp(copy.get());
    if(ISMAPELE) AN_mapeid(copy.get());
    if((r=AN_checknew(copy.get(),1,ISHOWDETAIL))!=AN_CMD_NORMAL) return r;
    if(my_mkdir(OUTDIR)!=0 || my_mkdir(LIBDIR)!=0) { std::cerr<<"Cannot create output/library directories\n"; return AN_CMD_ERROR; }
    if((r=AN_output(copy.get(),0))!=AN_CMD_NORMAL) return r;
    ++search_newn;
    return AN_CMD_NORMAL;
}
void printPlan() {
    std::cout<<"RG2 "<<RG2_VERSION<<" | dimension="<<DIMENSION<<" | seed="<<STARTRNDSEED<<" | limit="<<RUNLIMIT<<" (mode "<<RUNLIMITMOD<<")\n";
    std::cout<<"Output: "<<OUTDIR<<"\nLibrary: "<<LIBDIR<<"\n";
    if(!workflow().enabled) { std::cout<<"Built-in search: randnet -> checkcell -> link -> checknet -> relax -> checkbond -> map -> checknew -> output\n"; return; }
    int i=0;
    for(const auto *p:{&workflow().init,&workflow().search,&workflow().finalize}) {
        std::cout<<"["<<std::vector<std::string>{"init","search","finalize"}[i++]<<"]\n";
        for(const auto &s:*p) std::cout<<"  "<<s.line<<" ["<<s.stage<<"] "<<s.command<<"\n";
    }
}
static std::string json(const std::string &s) {
    std::ostringstream o; o<<'"';
    for(unsigned char c:s) { switch(c) {case '"':o<<"\\\"";break;case '\\':o<<"\\\\";break;case '\n':o<<"\\n";break;case '\r':o<<"\\r";break;case '\t':o<<"\\t";break;default: if(c<32) o<<"\\u"<<std::hex<<std::setw(4)<<std::setfill('0')<<int(c)<<std::dec; else o<<c;}}
    o<<'"'; return o.str();
}
void writeReport(const std::string &path, int code, const std::string &config, unsigned seed) {
    if(path.empty()) return;
    std::filesystem::path target=path;
    if(!target.parent_path().empty()) std::filesystem::create_directories(target.parent_path());
    std::ofstream f(target); if(!f) throw std::runtime_error("cannot write report: "+path);
    const auto &m=metrics();
    f<<"{\n  \"version\": "<<json(RG2_VERSION)<<",\n  \"config\": "<<json(config)<<",\n  \"exit_code\": "<<code<<",\n  \"seed\": "<<seed<<",\n  \"final_rng_state\": "<<my_randget().stat
     <<",\n  \"attempts\": "<<search_stepn<<", \"networks\": "<<search_netn<<", \"found\": "<<search_foundn<<", \"new\": "<<search_newn
     <<",\n  \"bond_builds\": "<<m.bondBuilds<<", \"comparison_preparations\": "<<m.comparisonPreparations<<",\n  \"last_candidate_count\": "<<m.candidateCount<<", \"candidate_capacity_bytes\": "<<m.candidateCapacityBytes
     <<",\n  \"resolved_input\": [";
    bool sep=false; for(const auto &l:resolvedSettings()) { if(sep) f<<","; sep=true; f<<json(l); } f<<"],\n  \"stages\": [";
    sep=false;
    for(const auto *p:{&workflow().init,&workflow().search,&workflow().finalize}) for(const auto &s:*p) {
        if(sep) f<<","; sep=true;
        f<<"\n    {\"source\":"<<json(s.source)<<",\"line\":"<<s.line<<",\"stage\":"<<json(s.stage)<<",\"command\":"<<json(s.command)<<",\"calls\":"<<s.calls<<",\"passed\":"<<s.passed<<",\"rejected\":"<<s.rejected<<",\"errors\":"<<s.errors<<",\"seconds\":"<<std::setprecision(9)<<s.seconds<<"}";
    }
    f<<"\n  ]\n}\n";
    if(!f) throw std::runtime_error("report write failed: "+path);
}
}
