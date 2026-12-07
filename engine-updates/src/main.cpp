#include "AtomNet/AtomNet.h"
#include "frontend/Workflow.h"
#include "Comman/Extlib.h"
#include "RG2_version.h"
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef RG2_WITHGUI
#include "AtomNetWin/GuiHost.h"
#endif
#ifdef WINNT
#include <windows.h>
#endif
namespace {
void stopped(int) { isStop=1; }
int exitCode(int r) { return r==AN_CMD_NORMAL || r==AN_CMD_EXIT || r==AN_CMD_HELP ? 0 : r==AN_CMD_FAILED ? 2 : 1; }
const char *help=R"(RG2 2.1 — crystal structure search in graph space
Usage: rg2 -p para.ini [options]
       rg2 -p para.ini --validate
       rg2 -p para.ini --plan
       rg2 -p para.ini -c 'load diamond.vasp; link; checkbond 1'
       rg2 -t

  --gui, -g           Open the native Windows/OpenGL window.
  --no-gui, -ng       Run without a graphics window.
  --open FILE         Open a structure in the window. Windows: no arguments opens GUI.
  -p, --config FILE    Input file; defaults to para.ini (none for -c/-t).
  -w, --workflow FILE  Override workflow; sections: [init], [search], [finalize].
  --validate          Check input and commands; execute no workflow commands.
  --plan              Validate and display the actual workflow.
  --seed N            Reproducible seed (1..2147483647).
  --limit N           Maximum attempts; sets RUNLIMITMOD=0, N >= 1.
  --set 'KEY VALUE'    Override one parameter; may be repeated.
  --report FILE       Write JSON input snapshot, seed, outcomes and stage timings.
  --trace             Print each workflow command with source and line.
  --cwd DIR           Set working directory before reading configuration.
  -c 'COMMANDS'       Run commands separated by semicolons; stop on failure.
  -t                  Interactive command mode; EOF exits cleanly.
  -s, --quiet         Suppress normal output (errors still go to stderr).
  -v, --version       Version and original author declaration.
  -h, --help          This help; internal command 'help' lists engine commands.

Exit codes: 0 completed; 1 input/runtime/I/O error; 2 command/check rejected;
            130 interrupted. Rejected search candidates are normal outcomes.
Relative config paths are resolved from the file containing that setting.
Workflow load/save paths are relative to the workflow file.
No match within a search budget is a successful run, not a new structure.
See docs/USER_GUIDE_zh.md and tools/workflow-builder.html.
)";
}
int main(int argc,char **argv) {
#ifdef WINNT
    SetConsoleOutputCP(CP_UTF8); SetConsoleCP(CP_UTF8);
#endif
    std::string config,commands,workflowPath,report,cwd,openStructure,guiSmoke;
#ifdef RG2_WITHGUI
    bool gui=argc==1;
#else
    bool gui=false;
#endif
    std::vector<std::string> overrides;
    bool commandMode=false,interactive=false,validate=false,plan=false,trace=false,quiet=false,hasConfig=false;
    try {
        for(int i=1;i<argc;++i) {
            std::string a=argv[i];
            auto value=[&]() -> std::string { if(i+1>=argc) throw std::runtime_error("missing argument for "+a); return argv[++i]; };
            if(a=="--help" || a=="-h") {std::cout<<help;return 0;}
            else if(a=="--version" || a=="-v") {printf(str_verinfofmt,str_app_name,str_app_ver,str_compile_date,str_compile_time);printf("%s",str_statement);return 0;}
            else if(a=="--gui" || a=="-g") gui=true;
            else if(a=="--no-gui" || a=="-ng") gui=false;
            else if(a=="--open") {openStructure=value();gui=true;}
            else if(a=="--gui-smoke") {guiSmoke=value();gui=true;}
            else if(a=="-p" || a=="--config") {config=value();hasConfig=true;}
            else if(a=="-w" || a=="--workflow") workflowPath=value();
            else if(a=="--report") report=value();
            else if(a=="--cwd") cwd=value();
            else if(a=="-c") {commands=value();commandMode=true;}
            else if(a=="-t") interactive=true;
            else if(a=="--validate") validate=true;
            else if(a=="--plan") {plan=true;validate=true;}
            else if(a=="--trace") trace=true;
            else if(a=="-s" || a=="--quiet") quiet=true;
            else if(a=="--set") overrides.push_back(value());
            else if(a=="--seed" || a=="--limit") {
                auto v=value(); size_t n=0; long long x=std::stoll(v,&n);
                if(n!=v.size() || x<1 || x>2147483647) throw std::runtime_error(a+" needs an integer in 1..2147483647");
                overrides.push_back(std::string(a=="--seed"?"STARTRNDSEED ":"RUNLIMIT ")+v);
                if(a=="--limit") overrides.push_back("RUNLIMITMOD 0");
            } else if(!a.empty() && a[0]!='-' && openStructure.empty()) {openStructure=a;gui=true;}
            else throw std::runtime_error("unknown option: "+a);
        }
#ifndef RG2_WITHGUI
        if(gui)throw std::runtime_error("This build has no native GUI. Use the Windows GUI build.");
#endif
        if(!cwd.empty()) std::filesystem::current_path(cwd);
#ifdef RG2_WITHGUI
        if(gui && !hasConfig && cwd.empty() && !std::filesystem::exists("para.ini")) {
            wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);
            if(n>0 && n<32768 && std::filesystem::exists(std::filesystem::path(path).parent_path()/"para.ini"))
                std::filesystem::current_path(std::filesystem::path(path).parent_path());
        }
#endif
        if(!hasConfig) config=(commandMode || interactive)?"":"para.ini";
        if(gui && !hasConfig && !std::filesystem::exists(config))config.clear();
        LogSwitch(0); // Validation does not create log directories or run INITCMD.
        SwitchStdOut(0);
        int result=AN_init(config.c_str());
        SwitchStdOut(1);
        if(result!=AN_CMD_NORMAL) {
#ifdef RG2_WITHGUI
            if(gui)MessageBoxW(nullptr,L"参数读取失败，详细原因见控制台。",L"RG2",MB_ICONERROR);
#endif
            return 1;
        }
        for(const auto &s:overrides) if(rg2::applySetting(s,"<command line>",1)!=AN_CMD_NORMAL) return 1;
        if(!overrides.empty() && AN_setting("postinit")==AN_CMD_ERROR) return 1;
        if(!workflowPath.empty() && rg2::loadWorkflow(workflowPath,true)!=AN_CMD_NORMAL) return 1;
        rg2::workflow().trace=trace;
        if(rg2::validateSettings(!commandMode && !interactive && !gui)!=AN_CMD_NORMAL) return 1;
        if(commandMode) {std::string why;if(rg2::validateCommands(commands,why)) {std::cerr<<why<<"\n";return 1;}}
        if(validate) { if(plan) rg2::printPlan(); std::cout<<"Validation OK. No commands were executed.\n"; return 0; }
        if(quiet) SwitchStdOut(0);
        else if(!commandMode) std::cout<<"RG2 "<<RG2_VERSION<<"\n";
        LogSwitch(commandMode?0:1);
        std::unique_ptr<AN_NET,decltype(&AN_free)> net(AN_new(100,1000,DEFSG),AN_free);
        if(!net) throw std::bad_alloc();
        std::signal(SIGINT,stopped); std::signal(SIGTERM,stopped);
        isStop=0;
        AN_cmd(nullptr,"srand2"); unsigned actualSeed=my_randget().stat;
        if(!commandMode && !interactive) AN_loadLib(LIBDIR);
        result=rg2::runPhase(rg2::workflow().init,net.get(),false);
#ifdef RG2_WITHGUI
        if(gui && !validate) {
            if(result==AN_CMD_NORMAL && !openStructure.empty()) result=rg2::runCommands(net.get(),"load \""+openStructure+"\"; linknear");
            if(result==AN_CMD_NORMAL && commandMode)result=rg2::runCommands(net.get(),commands);
            if(result==AN_CMD_NORMAL)result=RunGUI(net.get(),config,report,actualSeed,guiSmoke);
            AN_clearlib();AN_uninit();return exitCode(result);
        }
#endif
        if(result==AN_CMD_NORMAL) {
            if(commandMode) result=rg2::runCommands(net.get(),commands);
            else if(interactive) {
                std::string line;
                while(std::cout<<"rg2> " && std::getline(std::cin,line)) {
                    result=rg2::runCommands(net.get(),line);
                    if(result==AN_CMD_EXIT || isStop) break;
                }
            } else result=AN_search(net.get(),nullptr,&isStop);
        }
        if(result==AN_CMD_NORMAL && !isStop) result=rg2::runPhase(rg2::workflow().finalize,net.get(),false);
        int code=isStop && result!=AN_CMD_EXIT ? 130 : exitCode(result);
        if(!commandMode && !interactive) std::cout<<"Search complete: attempts="<<search_stepn<<", networks="<<search_netn<<", found="<<search_foundn<<", new="<<search_newn<<"\n";
        rg2::writeReport(report,code,config,actualSeed);
        AN_clearlib(); AN_uninit();
        return code;
    } catch(const std::exception &e) { SwitchStdOut(1); std::cerr<<"RG2: "<<e.what()<<"\n"; return 1; }
}
