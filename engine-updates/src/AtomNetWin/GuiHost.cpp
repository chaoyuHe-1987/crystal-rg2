#include "GuiHost.h"
#include "GuiConsole.h"
#include "DrawStruct.h"
#include "../frontend/Workflow.h"
#include "../RG2_version.h"
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <iostream>
#include <stdexcept>
extern WinGLDat *wp;
extern AN_NET *netp;
void do_preparewin(WinGLDat *);
int do_dropfile(const char *);
int do_keydown(unsigned char);
namespace {
bool busy=false,closing=false,pumping=false;
std::string configPath,reportPath,smokePath,lastCommand="info";
unsigned startSeed=0;
int guiResult=AN_CMD_NORMAL;
std::wstring wide(const std::string &s) {
    if(s.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    if(!n)throw std::runtime_error("Invalid UTF-8 text");
    std::wstring w(n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),w.data(),n);return w;
}
std::string utf8(const std::wstring &w) {
    if(w.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);
    std::string s(n,'\0');WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),s.data(),n,nullptr,nullptr);return s;
}
std::filesystem::path appDir() {
    wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n || n>=32768)throw std::runtime_error("Cannot locate RG2 executable");
    return std::filesystem::path(path).parent_path();
}
void error(const std::string &text) { MessageBoxW(wp?wp->hWnd:nullptr,wide(text).c_str(),L"RG2",MB_OK|MB_ICONERROR); }
std::wstring selectFile(bool save,bool config=false,bool flow=false) {
    wchar_t file[32768]={0};OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=wp->hWnd;
    ofn.lpstrFile=file;ofn.nMaxFile=32768;
    ofn.lpstrFilter=config?L"RG2 parameters (*.ini)\0*.ini\0All files\0*.*\0":flow?L"RG2 workflow\0*.rgflow;*.txt\0All files\0*.*\0":L"Crystal structures\0*.vasp;*.cif;*.res;*.cell;POSCAR;CONTCAR\0All files\0*.*\0";
    ofn.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save)ofn.lpstrDefExt=L"vasp";
    return (save?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn))?std::wstring(file):std::wstring();
}
void pump() {
    if(pumping || !wp)return;
    static DWORD last=0;DWORD now=GetTickCount();if(now-last<30)return;last=now;
    pumping=true;MSG msg{};int count=0;
    while(count++<64 && PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
        if(msg.message==WM_QUIT){closing=true;isStop=1;break;}
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    pumping=false;
}
INT_PTR CALLBACK commandDialog(HWND h,UINT message,WPARAM w,LPARAM) {
    if(message==WM_INITDIALOG) {
        SetWindowTextW(h,L"RG2 命令输入");SetDlgItemTextW(h,1002,L"输入命令；多条命令用分号分隔。例：linknear; relax; save result.vasp");
        SetDlgItemTextW(h,IDOK,L"运行");SetDlgItemTextW(h,IDCANCEL,L"取消");SetDlgItemTextW(h,1001,wide(lastCommand).c_str());
        SendDlgItemMessageW(h,1001,EM_SETLIMITTEXT,1000,0);
        SetFocus(GetDlgItem(h,1001));
        SendDlgItemMessageW(h,1001,EM_SETSEL,0,-1);
        return FALSE; // We explicitly focused the edit control.
    }
    if(message==WM_COMMAND && LOWORD(w)==IDOK) {
        wchar_t text[1024];GetDlgItemTextW(h,1001,text,1024);lastCommand=utf8(text);EndDialog(h,IDOK);return TRUE;
    }
    if(message==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    return FALSE;
}
void launch(const std::filesystem::path &file,const std::wstring &args=L"",const std::filesystem::path &cwd={}) {
    if(!std::filesystem::exists(file)){error("File not found: "+utf8(file.wstring()));return;}
    auto r=ShellExecuteW(wp->hWnd,L"open",file.c_str(),args.empty()?nullptr:args.c_str(),cwd.empty()?nullptr:cwd.c_str(),SW_SHOWNORMAL);
    if(reinterpret_cast<INT_PTR>(r)<=32)error("Cannot open: "+utf8(file.wstring()));
}
void CALLBACK smokeTimer(HWND h,UINT,UINT_PTR id,DWORD) {
    KillTimer(h,id);
    try {
        bool ok=netp->nn>0 && rg2GuiCommand(netp,"linknear")==AN_CMD_NORMAL;
        const char *renderer=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        const char *version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        auto before=my_randget();do_keydown(VK_RIGHT);do_keydown(VK_LEFT);
        WinGL_resetview(wp);
        std::ofstream f(smokePath);
        f<<"{\n\"window_created\":true,\n\"atoms\":"<<netp->nn<<",\n\"renderer\":"<<std::quoted(renderer?renderer:"")<<",\n\"opengl\":"<<std::quoted(version?version:"")<<",\n\"passed\":"<<(ok && renderer?"true":"false")<<"\n}\n";
        f.close();if(!f || !ok || !renderer)guiResult=AN_CMD_ERROR;
        WinGL_capture(wp,(smokePath+".png").c_str());
        if(my_randget().stat!=before.stat)guiResult=AN_CMD_ERROR;
    } catch(const std::exception &e){std::cerr<<e.what()<<"\n";guiResult=AN_CMD_ERROR;}
    rg2GuiClose();
}
}
int rg2GuiCommand(AN_NET *net,const char *text,bool dialogErrors) {
    try {
        auto commands=rg2::splitCommands(text);
        if(commands.size()==1 && rg2::firstWord(commands[0])=="stop"){isStop=1;return AN_CMD_NORMAL;}
        if(busy){MessageBeep(MB_ICONINFORMATION);return AN_CMD_FAILED;}
        busy=true;isRuning=1;isStop=0;int result=AN_CMD_NORMAL;
        for(const auto &command:commands) {
            std::string why;const auto word=rg2::firstWord(command);
            if(rg2::validateCommands(command,why) && why.rfind("unknown command:",0)!=0) {std::cerr<<why<<"\n";result=AN_CMD_ERROR;break;}
            bool search=word=="start";
            if(search) {
                if(rg2::validateSettings(true)!=AN_CMD_NORMAL){result=AN_CMD_ERROR;break;}
                startSeed=my_randget().stat;
                for(auto *phase:{&rg2::workflow().search,&rg2::workflow().finalize})for(auto &s:*phase){s.calls=s.passed=s.rejected=s.errors=0;s.seconds=0;}
                if(idSelected>=0 && idSelected<net->nn && isSelFixed>=0)net->snp[nid2sid(net,idSelected)].isFixed=isSelFixed;
                idSelected=-1;isSelFixed=-1;traj_isPlay=0;
            }
            result=AN_cmd(net,command.c_str());
            if(result==AN_CMD_UNKNOWN || result==AN_CMD_HELP) {
                int graphics=WinGL_sendcmd(wp,command.c_str());
                result=(graphics==0 || result==AN_CMD_HELP)?AN_CMD_NORMAL:AN_CMD_ERROR;
            }
            if(search && result==AN_CMD_NORMAL && !isStop)result=rg2::runPhase(rg2::workflow().finalize,net,false);
            if(search && !reportPath.empty())rg2::writeReport(reportPath,isStop?130:result==AN_CMD_NORMAL?0:1,configPath,startSeed);
            if(result==AN_CMD_EXIT){rg2GuiClose();break;}
            if(result!=AN_CMD_NORMAL)break;
        }
        isRuning=0;busy=false;
        if(closing)PostQuitMessage(0);
        else if(result==AN_CMD_ERROR && dialogErrors)error("命令执行失败，详细原因见控制台。\n"+std::string(text));
        InvalidateRect(wp->hWnd,nullptr,FALSE);return result;
    } catch(const std::exception &e){isRuning=0;busy=false;
        if(dialogErrors) error(e.what()); else std::cerr<<e.what()<<"\n";
        return AN_CMD_ERROR;}
}
void rg2GuiClose(){closing=true;isStop=1;if(!busy)PostQuitMessage(0);}
int rg2GuiMenu(unsigned id) {
    try {
        if(id==guiConsole::lineReady) {
            std::wstring line;
            if(!guiConsole::takeLine(line) || closing) return 0;
            std::string command=rg2::trim(utf8(line));
            if(busy && command!="stop") {
                std::cerr<<"RG2 正在运行，输入 stop 可中止任务。\n";
            } else if(!command.empty()) {
                int result=rg2GuiCommand(netp,command.c_str(),false);
                if(result!=AN_CMD_NORMAL && result!=AN_CMD_EXIT)
                    std::cerr<<"命令未完成："<<command<<"\n";
            }
            if(!closing) std::cout<<"rg2> "<<std::flush;
            return 0;
        }
        if(id==202){isStop=1;return 0;}
        if(id==104){rg2GuiClose();return 0;}
        if(busy){MessageBeep(MB_ICONINFORMATION);return 0;}
        if(id==101) {auto p=selectFile(false);if(!p.empty())rg2GuiCommand(netp,("load \""+utf8(p)+"\"; linknear").c_str());}
        if(id==102) {auto p=selectFile(false,true);if(!p.empty())launch(appDir()/L"rg2.exe",L"--gui -p \""+p+L"\"",std::filesystem::path(p).parent_path());}
        if(id==103) {auto p=selectFile(true);if(!p.empty())rg2GuiCommand(netp,("save \""+utf8(p)+"\"").c_str());}
        if(id==201)rg2GuiCommand(netp,"start");
        if(id==203)rg2GuiCommand(netp,"step");
        if(id==204)rg2GuiCommand(netp,"relax");
        if(id==205)rg2GuiCommand(netp,"link");
        if(id==301)WinGL_resetview(wp);
        if(id==302){for(auto &n:LcRange)n=0;}
        if(id==303){for(auto &n:LcRange)n=1;}
        if(id==401) {
            auto file=selectFile(false,false,true);
            if(!file.empty()) {auto previous=rg2::workflow();if(rg2::loadWorkflow(utf8(file),true)!=AN_CMD_NORMAL){rg2::workflow()=previous;error("流程未加载，详细原因见控制台。");}else rg2::printPlan();}
        }
        if(id==402)launch(appDir()/L"tools"/L"workflow-builder.html");
        if(id==403)launch(appDir()/L"tools"/L"bond-studio"/L"run.bat",L"",appDir()/L"tools"/L"bond-studio");
        if(id==410 && DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),wp->hWnd,commandDialog,0)==IDOK)rg2GuiCommand(netp,lastCommand.c_str());
        if(id==501)do_keydown('H');
    } catch(const std::exception &e){error(e.what());}
    return 0;
}
void rg2GuiInitialize() {
    HMENU menu=CreateMenu(),file=CreatePopupMenu(),search=CreatePopupMenu(),view=CreatePopupMenu(),flow=CreatePopupMenu();
    AppendMenuW(file,MF_STRING,101,L"打开结构…");AppendMenuW(file,MF_STRING,102,L"在新窗口打开参数…");AppendMenuW(file,MF_STRING,103,L"保存结构…");AppendMenuW(file,MF_STRING,104,L"退出");
    AppendMenuW(search,MF_STRING,201,L"开始搜索  J");AppendMenuW(search,MF_STRING,202,L"停止  J");AppendMenuW(search,MF_STRING,203,L"搜索一步  S");AppendMenuW(search,MF_STRING,204,L"几何优化  Y");AppendMenuW(search,MF_STRING,205,L"建立成键  F");
    AppendMenuW(view,MF_STRING,301,L"重置视角  空格");AppendMenuW(view,MF_STRING,302,L"显示一个晶胞");AppendMenuW(view,MF_STRING,303,L"显示 3 × 3 × 3 晶胞");
    AppendMenuW(flow,MF_STRING,401,L"载入自定义流程…");AppendMenuW(flow,MF_STRING,410,L"输入命令…  F2");AppendMenuW(flow,MF_STRING,402,L"流程设计器");AppendMenuW(flow,MF_STRING,403,L"参照结构成键工作台");
    AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(file),L"文件");AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(search),L"搜索");AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(view),L"视图");AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(flow),L"流程与工具");AppendMenuW(menu,MF_STRING,501,L"帮助  H");
    SetMenu(wp->hWnd,menu);DrawMenuBar(wp->hWnd);
    SetWindowTextW(wp->hWnd,wide(std::string("RG2 ")+RG2_VERSION+" — 结构与搜索 | J 开始/停止 · H 帮助 · F2 命令").c_str());
    WinGL_show(wp,1);rg2::uiPoll=pump;
    if(guiConsole::start(wp->hWnd))
        std::cout<<"在此输入 RG2 命令，按回车执行。可先试 info 或 help。\nrg2> "<<std::flush;
    if(!smokePath.empty())SetTimer(wp->hWnd,991,800,smokeTimer);
}
void rg2GuiShutdown(){guiConsole::shutdown();rg2::uiPoll=nullptr;traj_isPlay=0;}
int RunGUI(AN_NET *net,const std::string &config,const std::string &report,unsigned seed,const std::string &smoke) {
    netp=net;configPath=config;reportPath=report;startSeed=seed;smokePath=smoke;closing=false;busy=false;guiResult=AN_CMD_NORMAL;
    wp=WinGL_new();if(!wp)return AN_CMD_ERROR;RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    wp->winwidth=area.right-area.left>960?900:640;
    wp->winheight=area.bottom-area.top>800?720:480;do_preparewin(wp);
    int result=WinGL_start(wp);
    rg2::uiPoll=nullptr;free(wp);wp=nullptr;netp=nullptr;
    return result==0?guiResult:AN_CMD_ERROR;
}

void rg2GuiRgs() {
    if(busy)return;busy=true;isStop=0;
    void *args[3]={netp,&isRuning,&isStop};AN_RGS_thread(args);
    isRuning=0;busy=false;if(closing)PostQuitMessage(0);
}
