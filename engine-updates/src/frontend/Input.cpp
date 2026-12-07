#include "Workflow.h"
#include "../AtomNet/AtomNet.h"
#include "../Comman/ReadDat.h"
#include "../Comman/Extlib.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
namespace rg2 {
#include "Schema.inc"
static std::map<std::string,int> aliases;
static std::vector<std::string> resolved;
static std::set<std::filesystem::path> activeFiles;
const std::vector<std::string> &resolvedSettings() { return resolved; }
static double number(const std::string &s, bool integer=false) {
    char *end=nullptr; double d=strtod(s.c_str(),&end);
    if(end==s.c_str() || *end || !std::isfinite(d) || std::abs(d)>std::numeric_limits<float>::max() || (integer && (d!=std::floor(d) || d<std::numeric_limits<int>::min() || d>std::numeric_limits<int>::max())))
        throw std::runtime_error("invalid "+std::string(integer?"integer":"number")+": "+s);
    return d;
}
static std::pair<double,double> range(const std::string &s, bool integer=false) {
    static const std::regex re(R"(^([+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)(?:-([+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?))?$)");
    std::smatch m;
    if(!std::regex_match(s,m,re)) throw std::runtime_error("invalid range: "+s);
    double a=number(m[1],integer),b=m[2].matched?number(m[2],integer):a;
    if(a>b) std::swap(a,b); return {a,b};
}
static int typeId(const std::string &s, bool zero=false) {
    auto a=aliases.find(s); if(a!=aliases.end()) return a->second;
    for(int i=1;i<ESN;++i) if(s==eleSym[i]) return i;
    int i=int(number(s,true)); if(i<(zero?0:1) || i>=ESN) throw std::runtime_error("atom type must be in 1..111: "+s);
    return i;
}
std::string expandCommandTypes(const std::string &command) {
    auto t=tokens(command); if(t.empty() || isAtomEditHelp(t))return command;
    const std::map<std::string,int> indices={{"add",1},{"adda",2},{"addtoatom",2},{"addb",3},{"addtobond",3},{"elesub",2}};
    auto entry=indices.find(t[0]);if(entry==indices.end())return command;
    if(t.size()<size_t(entry->second+1))throw std::runtime_error("missing atom types for "+t[0]);
    for(int i=1;i<=entry->second;++i) {
        if(t[i]=="-1" && (t[0]=="elesub") && i==1)continue;
        t[i]=std::to_string(typeId(t[i],t[0]=="elesub" && i==2));
    }
    std::string out;for(const auto &v:t) {if(!out.empty())out+=' ';out+=v;}return out;
}
static std::string normalize(std::string s) {
    char quote=0;
    for(char &c:s) { if(quote) { if(c==quote) quote=0; } else if(c=='\'' || c=='"') quote=c; else if(c=='=' || c=='[' || c==']' || c==':') c=' '; }
    return s;
}
static std::string pathValue(const std::string &value,const std::string &source) {
    std::filesystem::path p=value;
    if(p.is_relative() && source!="<command line>" && source!="<command>") p=std::filesystem::path(source).parent_path()/p;
    auto s=p.lexically_normal().string(); if(s.size()>700) throw std::runtime_error("path is too long"); return s;
}
static int readFile(const std::string &path);
int applySetting(const std::string &line,const std::string &source,int ln,bool execute) {
    try {
        // Strip comments while preserving quoted path characters; settings take one line.
        auto parts=splitCommands(line);
        if(parts.empty()) return AN_CMD_NORMAL;
        if(parts.size()!=1) throw std::runtime_error("use one setting per line; quote SRCHCMD/INITCMD command lists");
        std::string raw=parts[0];
        auto t=tokens(normalize(raw));
        if(t.empty()) return AN_CMD_NORMAL;
        std::string key=t[0];
        if(key=="set") { t.erase(t.begin()); if(t.empty()) throw std::runtime_error("missing setting name"); key=t[0]; }
        if(!execute && (key=="TYPE" || key=="INCLUDE" || key=="WORKFLOW" || key=="CUSTOMSEARCHBATPATH" || key=="SRCHCMD" || key=="INITCMD"))
            throw std::runtime_error("workflow cannot change its definition, aliases or included files");
        if(key=="TYPE") {
            if(t.size()!=3 || !std::regex_match(t[1],std::regex("[A-Za-z_][A-Za-z_0-9]*"))) throw std::runtime_error("TYPE syntax: TYPE C_sp2 = 111");
            int id=typeId(t[2]);
            if(aliases.count(t[1]) && aliases[t[1]]!=id) throw std::runtime_error("alias redefined: "+t[1]);
            for(int e=1;e<ESN;++e) if(t[1]==eleSym[e] && e!=id) throw std::runtime_error("cannot shadow chemical element: "+t[1]);
            aliases[t[1]]=id; resolved.push_back("TYPE "+t[1]+" "+std::to_string(id)); return AN_CMD_NORMAL;
        }
        if(key=="INCLUDE") {
            if(t.size()!=2) throw std::runtime_error("INCLUDE needs one quoted filename");
            return readFile(pathValue(t[1],source));
        }
        if(key=="WORKFLOW" || key=="CUSTOMSEARCHBATPATH") {
            if(t.size()!=2) throw std::runtime_error(key+" needs one quoted filename");
            if(workflow().enabled) throw std::runtime_error("use exactly one WORKFLOW or CUSTOMSEARCHBATPATH; do not mix with SRCHCMD");
            resolved.push_back(key+" "+pathValue(t[1],source));
            return loadWorkflow(pathValue(t[1],source),key=="WORKFLOW");
        }
        if(key=="SRCHCMD" || key=="INITCMD") {
            // Legacy semicolon lists are handled before entering this function by readFile.
            std::string commands=trim(raw.substr(raw.find(key)+key.size()));
            if(!commands.empty() && commands[0]=='=') commands=trim(commands.substr(1));
            if(commands.size()>1 && (commands[0]=='"' || commands[0]=='\'') && commands.back()==commands[0]) commands=commands.substr(1,commands.size()-2);
            if(workflow().strict && key=="SRCHCMD") throw std::runtime_error("SRCHCMD cannot be combined with WORKFLOW");
            for(const auto &cmd:splitCommands(commands)) {
                std::string why; if(validateCommands(cmd,why,true)) throw std::runtime_error(why);
                Step s; s.command=cmd;s.source=source;s.line=ln;s.stage=key=="SRCHCMD"?"legacy search":"INITCMD";
                if(key=="SRCHCMD") { workflow().enabled=true; workflow().search.push_back(s); }
                else workflow().init.push_back(s);
            }
            resolved.push_back(raw); return AN_CMD_NORMAL;
        }
        if(key=="BONDS") key=t[0]="ADDBONDLIST";
        static const std::set<std::string> paths={"OUTDIR","OUTORIGDIR","LIBDIR","LOADDIR","SPOINTFILENAME","LOADFILE"};
        if(paths.count(key)) {
            if(t.size()!=2) throw std::runtime_error(key+" needs one quoted path");
            t[1]="\""+pathValue(t[1],source)+"\"";
        }
        auto spec=numericSpecs.find(key);
        if(spec!=numericSpecs.end()) {
            int indices=spec->second.first;
            if(t.size()!=size_t(indices+2)) throw std::runtime_error(key+" expects "+std::to_string(indices)+" type indices and one value");
            for(int i=1;i<=indices;++i) t[i]=std::to_string(typeId(t[i],true));
            double value=number(t.back(),spec->second.second=="%d" || spec->second.second=="%ld");
            if(key=="LINKMAX" && (value<0 || value>MAXLINK)) throw std::runtime_error("LINKMAX must be 0..12");
            if(key=="BONDANG" && std::abs(value)>180) throw std::runtime_error("BONDANG must be between -180 and 180 degrees");
        }
        if(key=="AELE" || key=="ADDBONDLIST" || key=="MAPELE") {
            if(t.size()<2) throw std::runtime_error("missing atom types");
            if(key=="ADDBONDLIST" && (t.size()<3 || t.size()>MAXLINK+2)) throw std::runtime_error("ADDBONDLIST needs one center and 1..12 neighbors");
            if(key=="AELE" && t.size()>ESN) throw std::runtime_error("too many atom types");
            if(key=="MAPELE" && t.size()<3) throw std::runtime_error("MAPELE needs a physical element and at least one virtual type");
            for(size_t i=1;i<t.size();++i) t[i]=std::to_string(typeId(t[i],key=="MAPELE" && i==1));
        }
        if(key=="GID" || key=="BONDRINGINC" || key=="BONDRINGEXC" || key=="ANUMRAT") {
            if(t.size()<2) throw std::runtime_error("missing list");
            size_t count=0,limit=key=="GID" ? 230 : key=="ANUMRAT" ? ESN : 10;
            for(size_t i=1;i<t.size();++i) { auto r=range(t[i],true); if(r.first<0 || r.second>100000 || (key=="GID" && (r.first<1 || r.second>230))) throw std::runtime_error("list value out of range"); count+=size_t(r.second-r.first+1); }
            if(count>limit) throw std::runtime_error("list exceeds storage limit "+std::to_string(limit));
        }
        if(key=="LCPARA" || key=="AELENUM" || key=="ATOMNUM" || key=="ATOMDENS" || key=="CUTRANG") {
            size_t n=t.size()-1;
            if(!n || (key=="LCPARA" && n!=6) || (key=="CUTRANG" && n!=3) || ((key=="ATOMNUM" || key=="ATOMDENS") && n!=1) || (key=="AELENUM" && n>ESN)) throw std::runtime_error("wrong number of ranges for "+key);
            for(size_t i=1;i<t.size();++i) range(t[i],key=="AELENUM" || key=="ATOMNUM");
        }
        std::string cmd="set";
        for(const auto &word:t) cmd+=" "+word;
        if(cmd.size()>=AN_CMD_MAXLEN) throw std::runtime_error("setting exceeds 1023 bytes");
        if(!execute) {if(!knownSettings.count(key) && key!="MAPELE") throw std::runtime_error("unknown setting: "+key);return AN_CMD_NORMAL;}
        int result=AN_setting(cmd.c_str());
        if(result!=AN_CMD_NORMAL) throw std::runtime_error("unknown or invalid setting: "+key);
        if(key=="BONDLEN") {int a=std::stoi(t[1]),b=std::stoi(t[2]);BONDLEN[b][a]=BONDLEN[a][b];}
        if(source!="<command>" && source!="<API>") resolved.push_back(cmd.substr(4));
        return AN_CMD_NORMAL;
    } catch(const std::exception &e) { std::cerr<<source<<":"<<ln<<": "<<e.what()<<"\n"; return AN_CMD_ERROR; }
}
static int readFile(const std::string &path) {
    std::filesystem::path canonical=std::filesystem::absolute(path).lexically_normal();
    if(activeFiles.size()>=16 || activeFiles.count(canonical)) { std::cerr<<path<<": cyclic INCLUDE or depth > 16\n"; return AN_CMD_ERROR; }
    std::ifstream f(path); if(!f) { std::cerr<<path<<": cannot open settings\n"; return AN_CMD_ERROR; }
    activeFiles.insert(canonical);
    std::string line; int ln=0,result=AN_CMD_NORMAL;
    while(std::getline(f,line)) {
        ++ln;
        if(ln==1 && line.compare(0,3,"\xEF\xBB\xBF")==0) line.erase(0,3);
        auto s=trim(line);
        if(s.empty() || s[0]=='#' || (s.front()=='[' && s.back()==']')) continue;
        // Legacy command lists may contain semicolons; preserve the whole list via quoting.
        if(firstWord(normalize(s))=="INITCMD" || firstWord(normalize(s))=="SRCHCMD") {
            auto pos=s.find_first_of(" =\t");
            if(pos==std::string::npos) {std::cerr<<path<<":"<<ln<<": missing command\n";result=AN_CMD_ERROR;break;}
            auto rest=trim(s.substr(pos));
            if(!rest.empty() && rest[0]=='=') rest=trim(rest.substr(1));
            if(rest.empty()) {std::cerr<<path<<":"<<ln<<": missing command\n";result=AN_CMD_ERROR;break;}
            if(rest[0]!='"' && rest[0]!='\'' && rest.find(';')!=std::string::npos) {
                // Pass directly, preserving nested quotes, through escaped-independent command splitter below.
                auto key=firstWord(normalize(s));
                try {
                    for(const auto &cmd:splitCommands(rest)) if(applySetting(key+" "+cmd,path,ln)!=AN_CMD_NORMAL) {result=AN_CMD_ERROR;break;}
                    if(result!=AN_CMD_NORMAL) break;
                    continue;
                } catch(const std::exception &e) {std::cerr<<path<<":"<<ln<<": "<<e.what()<<"\n";result=AN_CMD_ERROR;break;}
            }
        }
        result=applySetting(s,path,ln); if(result!=AN_CMD_NORMAL) break;
    }
    activeFiles.erase(canonical); return result;
}
int readSettings(const char *path) {
    aliases.clear();resolved.clear();activeFiles.clear();resetWorkflow();
    initcmds.clear();srchcmds.clear();CUSTOMSEARCH=0;ISPARAREAD=0;
    AN_setting("init");
    if(path && !*path) { AN_setting("postinit"); return AN_CMD_NORMAL; }
    std::string name=path?path:"para.ini";
    if(readFile(name)!=AN_CMD_NORMAL) return AN_CMD_ERROR;
    // Validate dimensional group limits before legacy postinit would silently discard invalid IDs.
    if(DIMENSION<1 || DIMENSION>3) {std::cerr<<"DIMENSION must be 1..3\n";return AN_CMD_ERROR;}
    if(!LCMATFILE[0]) for(int i=0;i<GIDNUM;++i) if(GIDLIST[i]>(DIMENSION==2?80:230)) {std::cerr<<"GID outside allowed group range for DIMENSION\n";return AN_CMD_ERROR;}
    if(AN_setting("postinit")==AN_CMD_ERROR) return AN_CMD_ERROR;
    ISPARAREAD=1;
    return validateWorkflow();
}
int validateSettings(bool search) {
    auto bad=[](const std::string &m) { std::cerr<<"Input validation: "<<m<<"\n"; return AN_CMD_ERROR; };
    if(RUNLIMIT<0 || RUNTIME<0 || RUNLIMITMOD<0 || RUNLIMITMOD>3) return bad("invalid search limit");
    if(RANDMOD!=0 && RANDMOD!=3 && RANDMOD!=6) return bad("RANDMOD must be 0, 3 or 6");
    if(DIMENSION<1 || DIMENSION>3 || OUTDIMENSION < -1 || OUTDIMENSION>3) return bad("invalid dimension");
    if(REPEATCHECK<0 || REPEATCHECK>7) return bad("REPEATCHECK must be 0..7");
    if(DEBUG_CALCNET_METHOD<0 || DEBUG_CALCNET_METHOD>1) return bad("DEBUG_CALCNET_METHOD must be 0 or 1");
    if(ATOMNUMMIN<1 || ATOMNUMMAX<ATOMNUMMIN) return bad("invalid ATOMNUM range");
    if(BONDLENMAX<=0 || SYMPREC<=0 || SYMPREC>=1) return bad("BONDLENMAX must be > 0 and SYMPREC in (0,1)");
    if(AN_STEP_MAX<1) return bad("AN_STEP_MAX must be positive");
    if(!search) return AN_CMD_NORMAL;
    if(!ISPARAREAD) return bad("search needs a settings file");
    if(RANDMOD!=6) {
        if(AELEN<1 || GIDNUM<1) return bad("AELE and GID must not be empty");
        std::set<int> seen;
        for(int i=0;i<AELEN;++i) {
            int e=AELE[i];
            if(e<1 || e>=ESN || !seen.insert(e).second) return bad("AELE contains an invalid or repeated type");
            if(AELENUMMIN[i]<0 || AELENUMMAX[i]<AELENUMMIN[i]) return bad("invalid AELENUM range");
            if(!AN_isbondlistSet(e) && LINKMAX[e]==MAXLINK) std::cerr<<"Warning: type "<<e<<" has no explicit ADDBONDLIST or LINKMAX; maximum coordination defaults to 12\n";
        }
        for(int i=0;i<6;++i) if(!std::isfinite(LCPARAMIN[i]) || !std::isfinite(LCPARAMAX[i]) || LCPARAMAX[i]<LCPARAMIN[i] || (i>=3 && (LCPARAMIN[i]<=0 || LCPARAMAX[i]>=180)) || (i<3 && (LCPARAMIN[i]<0 || (i<DIMENSION && LCPARAMIN[i]<=0)))) return bad("invalid LCPARA bounds; zero is allowed only for nonperiodic thickness");
    }
    if(!(OUTPUTRES || OUTPUTCIF || OUTPUTVASP || OUTPUTCELL) || !(OUTPUTORIGCELL || OUTPUTCONVCELL || OUTPUTPRIMCELL)) return bad("enable at least one output format and cell type");
    return validateWorkflow();
}
}
