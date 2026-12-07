#include <stdio.h>
#include "../frontend/Workflow.h"
#include <memory>
#include <stdarg.h>
#include "AtomNet.h"
#include "UniqueSupercells.h"
#include "../RG2_version.h"
extern  "C"
{
#include "../spglib/spglib.h"
}

#include <vector>
using std::vector;
#include <string>
using std::string;

int idSelected=-1; //选中的原子序号
int (*initStep)(AN_NET* np)=0; //搜索开始时的准备线程，用于同步图形显示
int isStop=0; //是否停止搜索的标记
int isRuning=0; //命令是否正在运行
int AN_cmd(AN_NET* np, const char * cmd) //执行一条命令
{
    int AN_cmdorig(AN_NET* np, const char * cmd);
    if(!cmd || strlen(cmd)>=AN_CMD_MAXLEN) return AN_CMD_ERROR;
    const int wasRunning=isRuning;
    isRuning=1;
    int res;
    try { const std::string expanded=rg2::expandCommandTypes(cmd); res=AN_cmdorig(np,expanded.c_str()); }
    catch(const std::exception &e) {fprintf(stderr,"%s\n",e.what());res=AN_CMD_ERROR;}
    isRuning=wasRunning;
    return res;
}
int AN_cmds(AN_NET* np, const char * cmd) //执行以分号分开的多条指令
{
    char buf[AN_CMD_MAXLEN]={0}; //读取缓冲
    strncpy(buf,cmd,sizeof(buf)-1);
    char *tk=buf, *sp;
    int res=AN_CMD_NORMAL;
    while((sp=AN_nextcmd(&tk))!=0)
    {
        if(!*sp)continue; //跳过空行
        res=AN_cmd(np,sp); //运行命令
        if(res!=AN_CMD_NORMAL)
        {
            if(res==AN_CMD_UNKNOWN)
                logwarn(1,"Unknown command: \"%s\" \n", sp);
            return res;
        }
    }
    return AN_CMD_NORMAL;
}
int AN_cmdv(AN_NET* np, const char * fmt,...) //变量作为参数运行一条命令
{
    char cmdbuf[AN_CMD_MAXLEN];
    va_list vlist;
    va_start(vlist,fmt);
    int written=vsnprintf(cmdbuf,sizeof(cmdbuf),fmt,vlist);
    va_end(vlist);
    if(written<0 || written>=AN_CMD_MAXLEN) return AN_CMD_ERROR;
    return AN_cmd(np,cmdbuf);
}
int AN_cmdorig(AN_NET* np, const char * cmd) 
{
    if(rg2::firstWord(cmd)=="accept") return rg2::acceptCandidate(np);
    char buf[AN_CMD_MAXLEN]; int rn,spos=0; //用于解析命令参数的临时变量
    //判断命令字符串中的下一个单词是否是指定值（注意，str开头不能有空格）：
    #define isNext(str) ( (sscanf(cmd+spos," %s%n", buf, &rn)==1) && (strcmp(buf,(str))==0) && (spos+=rn) )
    //获取之后的n个参数，fmt是格式字符串，指定参数类型，其开头必须有空格，且结尾不能有空格：
    #define getArg(n,fmt,...) ( (sscanf(cmd+spos, fmt"%n ", ##__VA_ARGS__, &rn)==n) && (spos+=rn) )
    //判断是否到达命令字符串末尾：
    #define isLast() ( sscanf(cmd+spos," %s%n", buf, &rn)!=1 )
    
    auto nextIsHelp = [&]() { return isNext("-h") || isNext("-help") || isNext("--help"); };

    const char cmdhelp[]=R"RG2HELP(RG2 2.1 命令说明（命令行版）
============================
load file                  读入结构；含空格路径加引号
save [file]                保存映射后的副本；不改变当前搜索类型
set PARAM values           修改当前全局参数，后续步骤和轮次继续生效
randnet                    按 RANDMOD 生成或读入一个候选
randpos [r]                扰动坐标
link [ratio [mark]]         按目标键长倍率成键
linknear                   在目标键长误差范围内成键
unlink                     删除当前连接，保留允许成键规则
clearbonds                 删除当前连接和全局允许成键规则
checkcell [verbose]        检查原子数、密度、组分
checknet [verbose]         检查成键对称性、配位、维度和环
relax [steps]              按几何目标弛豫；省略步数时至收敛或上限
checkbond [verbose]        检查当前类型的键长和键角
checknew [verbose]         与结构库比较
accept                     检查、复制映射、查重、输出并入库

add type [x y z [label]]   按分数坐标添加原子；省略坐标时随机生成
adda source type [x y z]   在原有 source 原子旁添加 type，位移为笛卡尔坐标
addb a b type [r [-nd]]    在 a-b 键上添加 type，r 是沿键位置比例
elesub old new [r [IDs]] [-sd]  按元素、概率及可选完整邻居列表替换
                          old=-1 忽略源类型；new=0 删除；不指定邻居则不过滤
scell na nb nc             正整数扩胞
fscell -h                  查看常规超胞枚举参数
fscell -unique -h          查看按母体对称性枚举非等价超胞的参数
setlatt a b c alpha beta gamma  改晶格并更新键矢量
rlatt 9_numbers            重定义晶胞
makep1 / prim / conv       无对称约束结构 / 原胞 / 惯用胞
findsym / symm             查找 / 应用对称性
info [id] / bondinfo [tol] 结构、原子或键长信息
cmp file1 [file2]          对比两个结构或与当前结构比较
loadlib [directory]        读取结构库
srand [seed]               设置随机种子
log text / msgon / msgoff  日志与显示
sys command               执行系统命令，非零状态按错误处理
help / ver / exit         帮助 / 版本 / 退出

严格流程用 WORKFLOW 指定：[init]、[search]、[finalize] 三阶段。
accept 必须是 [search] 最后一步；严格流程禁止直接 output 和递归 start/step。
--plan / --validate 仅检查，不执行命令。--report file.json 保存运行统计。
类型别名适用于 add、adda、addb、elesub 的元素参数。
addc/addtocycle 尚未实现，会明确返回错误。
其他历史工具命令见 docs/REFERENCE.md 和源文件；Windows 图形窗口中按 H 查看快捷键，F2 输入命令。
)RG2HELP";

    if(isNext("help")) //显示帮助信息
    {
        printf("%s",cmdhelp); //本模块的帮助信息
        AN_setting(cmd); //参数设置相关命令的帮助信息
        return AN_CMD_HELP; //传递给调用者
    }
    if(isNext("ver")) //显示程序版本
    {
        printf(str_verinfofmt,str_app_name,str_app_ver,str_compile_date,str_compile_time); //版本信息
        printf(str_statement); //程序声明
        return AN_CMD_NORMAL;
    }
    if(isNext("exit")) //退出
    {
        isStop=1;
        return AN_CMD_EXIT;
    }
    if(isNext("log")) //记录信息到日志
    {
        char fmt[1024],info[1024];
        getArg(1," %[^\n]",fmt);
        if(AN_getFmtInfo(np,fmt,info)<0)
            return AN_CMD_ERROR;
        logmsg(1,"loginfo: %s\n",info);
        return AN_CMD_NORMAL;
    }
    if(isNext("sys")) //运行系统命令
    {
        char cmdstr[1024];
        getArg(1," %[^\n]",cmdstr);
        int res=system(cmdstr);
        printf("%d\n",res);
        return res==0 ? AN_CMD_NORMAL : AN_CMD_ERROR;
    }
    
    if(isNext("e2s"))
    {
        if(isLast() && np!=0 && idSelected>=0)
            printf(" %s\n",eid2str(np->ndp[idSelected].eid));
        else
        {
            int eid;
            while(getArg(1," %d",&eid))
                printf(" %s",eid2str(eid));
            printf("\n");
            if(!isLast())
                dbgwarn("e2s: arguments must be number.\n");
        }
        return AN_CMD_NORMAL;
    }
    
    if(isNext("s2e"))
    {
        char str[8];
        while(getArg(1," %7s",str))
            printf(" %d",str2eid(str));
        printf("\n");
        return AN_CMD_NORMAL;
    }
    
    if(isNext("ispolar"))
    {
        if(isLast())
        {
            if(!np)
            {
                dbgerr("ispolar: No space group specified.\n");
                return AN_CMD_ERROR;
            }
            else
            {
                STRUCELL * cp=AN_net2symcell(np);
                if(!cp)
                {
                    dbgerr("ispolar: Failed findsym.\n");
                    return AN_CMD_ERROR;
                }
                if(isPolarSpaceGroup(cp->gid))
                    printf(" Yes\n");
                else
                    printf(" No\n");
                strucell_free(cp);
                return AN_CMD_NORMAL;
            }
        }
        else
        {
            while(!isLast())
            {
                int gid;
                if(getArg(1," %d",&gid))
                {
                    if(gid<=0 || gid>230)
                    {
                        dbgerr("ispolar: Space group ID must be in range [1,230].\n");
                        return AN_CMD_ERROR;
                    }
                    if(isPolarSpaceGroup(gid))
                        printf(" Yes");
                    else
                        printf(" No");
                }
                else
                {
                    dbgerr("ispolar: wrong argument: %s.\n",cmd+spos);
                    return AN_CMD_ERROR;
                }
            }
            printf("\n");
        }
        return AN_CMD_NORMAL;
    }
    
    if(isNext("detail"))
    {
        ISHOWDETAIL=!ISHOWDETAIL;
        return AN_CMD_NORMAL;
    }
    
    if(isNext("srand"))
    {
        int seed=0; //初始随机数种子
        if(!getArg(1," %d",&seed)) //第一个参数为种子，如果无参数
            seed=randSeedByTime();//通过时间自动产生种子
        my_srand(seed); //设置随机数种子
        loginfo(1,"Set rand seed: %d\n",seed);
        return AN_CMD_NORMAL;
    }
    if(isNext("srand2"))
    {
        if(STARTRNDSEED)
            AN_cmdv(np,"srand %d",STARTRNDSEED);
        else
            AN_cmdv(np,"srand");
        return AN_CMD_NORMAL;
    }
    
    if(isNext("step"))
    {
        isStop=0;
        int res=AN_searchstep(np,&isStop); //搜索一次
        if(res==AN_CMD_ERROR) //如果出现错误，终止搜索
        {
            logerr(1,"AN_searchstep returned AN_CMD_ERROR. Abort.\n");
            return AN_CMD_ERROR;
        }
        if(AN_STAT==AN_SEARCH_STAT_SUCCEED) //如果是新结构，记录日志
        {
            loginfo(1,"step: %ld, netn=%ld, found: %ld, new: %ld, time: %.2lfs\n",
                    search_stepn,search_netn,search_foundn,search_newn,search_runtime);
        }
        else //否则仅屏幕显示结果
        {
            dbginfo("step: %ld, netn=%ld, found: %ld, new: %ld, time: %.2lfs\n",
                    search_stepn,search_netn,search_foundn,search_newn,search_runtime);
        }
        return AN_CMD_NORMAL;
    }
    
    if(isNext("step1")) //搜索直到成功找到一个结构，除非超过了步数上限
    {
        int stepn=0;
        isStop=0;
        while(!(RUNLIMIT>0 && stepn>=RUNLIMIT))
        {
            stepn++;
            int res=AN_searchstep(np,&isStop);
            if(res==AN_CMD_ERROR)
                logerrret(0,AN_CMD_ERROR,"AN_searchstep returns AN_CMD_ERROR. Abort.\n");
            if(AN_STAT==AN_SEARCH_STAT_SUCCEED)
                return AN_CMD_NORMAL;
        }
        return AN_CMD_FAILED;
    }
    
    if(isNext("start"))
    {
        isStop=0;
        return AN_search(np,initStep,&isStop);
    }
    
    if(isNext("stop"))
    {
        isStop=1;
        return AN_CMD_NORMAL;
    }
    
    if(isNext("relax"))
    {
        int n=-1;
        isStop=0;
        if(1==getArg(1," %d",&n))
        {
            for(int i=0;i<n;i++)
                if(AN_step(np))
                    break;
        }
        else
        {
            double stf=getTimeSec();
            int res=AN_relax(np,&isStop,0);
            double etf=getTimeSec();
            if(ISHOWDETAIL)dbginfo("%.3fsec, %d steps.\n",etf-stf,res);
            return res;
        }
        return AN_CMD_NORMAL;
    }
    
    if(isNext("load"))
    {
        char filename[1024]={0};
        if(!getArg(1," %1023[^\n]",filename)) return AN_CMD_ERROR;
        if(0==AN_read(np,filename))
        {
            idSelected=-1;
            AN_updatNodeAll(np);
            return AN_calcnet(np,-1,0)==0 ? AN_CMD_NORMAL : AN_CMD_ERROR;
        }
        return AN_CMD_ERROR;
    }
    
    if(isNext("loadseed"))
    {
        MY_RANDSTAT rs;
        if(!getArg(1," %u",&rs.stat))
        {
            printf("Wrong argument: must be a number.\n");
            return AN_CMD_ERROR;
        }
        my_randset(rs);
        return AN_cmd(np,"step");
    }
    
    if(isNext("loadlib"))
    {
        char path[1024];
        if(getArg(1," %[^\n]",path))
            AN_loadLib(path);//载入结构库
        else
            AN_loadLib(LIBDIR);//载入结构库
        return AN_CMD_NORMAL;
    }
    
    if(isNext("save"))
    {
        char name[1024]="0.cif";
        std::unique_ptr<AN_NET,decltype(&AN_free)> mapped(AN_dup(np),AN_free);
        if(ISMAPELE)AN_mapeid(mapped.get());// Export a copy; keep optimization types in the working graph.
        if(getArg(1," %[^\n]",name)!=1)//若未指定文件名，则以数字序号命名，且默认是cif格式
            for(int id=0;my_QueryFile(name);id++)
                sprintf(name,"%d.cif",id);
        if(AN_save(mapped.get(),posdat_auto,name))
        {
            printf("Failed saving %s.\n",name);
            return AN_CMD_FAILED;
        }
        printf("Saved to %s.\n",name);
        return AN_CMD_NORMAL;
    }
    
    if(isNext("set"))
    {
        int result=rg2::applySetting(cmd+spos,"<command>",1);
        if(result==AN_CMD_NORMAL && np) {
            for(int i=0;i<np->nn;++i) np->ndp[i].linkmax=AN_getMaxln(np->ndp[i].eid);
            AN_updatBlidAll(np);AN_clearcmp(np);
        }
        return result;
    }
    
    if(isNext("sel"))
    {
        idSelected=-1;
        getArg(1," %d",&idSelected);
        if(idSelected>=0)
            printf("Atom %d selected.\n",idSelected);
        else
            printf("Selection cleared.\n");
        return AN_CMD_NORMAL;
    }
    
    if(isNext("info"))
    {
        int id=idSelected;
        getArg(1," %d",&id);
        if(id>=0)
        {
            AN_printisym(np,np->ndp[id].sid);
            AN_printi(np,id);
        }
        else
            AN_print(np);
        return AN_CMD_NORMAL;
    }
    
    if(isNext("bondinfo"))
    {
        vector<int> slidlist;
        vector<float> bondlenlist;
        vector<int> countlist;
        float tol=0.001;
        getArg(1," %f",&tol);
        for(int i=0;i<np->nn;i++)
        for(int j=0;j<np->ndp[i].linkn;j++)
        {
            int slid=np->ndp[i].links[j].slid;
            float bondlen=np->ndp[i].links[j].r;
            int isNew=1;
            for(int k=0;k<(int)slidlist.size();k++)
            {
                if( (np->gid>1 && slid==slidlist[k]) ||
                    fabs(bondlen-bondlenlist[k])<tol )
                {
                    countlist[k]++;
                    isNew=0;
                    break;
                }
            }
            if(isNew)
            {
                slidlist.push_back(slid);
                bondlenlist.push_back(bondlen);
                countlist.push_back(1);
            }
        }
        printf(" bondid\t bondlen\t count\n");
        for(int i=0;i<(int)slidlist.size();i++)
            printf(" %d\t %f\t %d\n",slidlist[i],bondlenlist[i],countlist[i]);
        return AN_CMD_NORMAL;
    }

    if(isNext("add"))
    {
        int eid;
        if(!getArg(1," %d",&eid))//获取元素编号
            eid=AN_getRandEid(np);
        vec3f pos;
        if(!getArg(3," %f %f %f",&pos.x,&pos.y,&pos.z))//尝试读取坐标参数,如果没有读取到坐标
        {
            int bp=idSelected;
            if(bp>=0)//如果选中了节点, 尝试在选中节点上生长
            {
                if(AN_CanAddBond(np,bp,eid)>0)//如果选中节点可继续成键
                {
                    int growres=AN_getGrowPos(np,bp,eid,&pos);//按照成键规则计算坐标
                    if(growres)
                    {
                        printf("AN_growPos failed: %d\n",growres);
                        return AN_CMD_NORMAL;
                    }
                    pos=np->mati*pos;//注意AN_growPos返回直角坐标，需要换算
                }
                else//否则，尝试在其旁边随机位置添加
                {
                    vec3f p0=np->ndp[bp].pos;
                    pos=p0+sphererand(BONDLEN[np->ndp[bp].eid][eid]);
                    pos=np->mati*pos;//换算到直接坐标
                }
            }
            else//否则，随机坐标
            {
                if(AN_getRandPos(np,eid,&pos))
                {
                    printf("AN_getRandPos failed.\n");
                    return AN_CMD_NORMAL;
                }
            }
        }
        char strbuf[1024],*label=strbuf;
        if(!getArg(1," %s",label))//尝试读取标签
            label=0;
        int addn=AN_addatom(np,eid,pos,label);//开始按对称性添加原子
        printf("%d atom added. eid=%d, pos=(%.3f, %.3f, %.3f), label=%s\n",
               addn,eid,pos.x,pos.y,pos.z,label);
        return AN_CMD_NORMAL;
    }
    
    if(isNext("mv") || isNext("move"))
    {
        int eid=-1; vec3f dr=vec3f(0,0,0);
        if(isLast()) printf("usage: mv|move eid [x [y [z]]]\n");
        getArg(4," %d %f %f %f",&eid,&dr.x,&dr.y,&dr.z);
        for(int i=0;i<np->sn;i++)
        {
            if(np->snp[i].eid!=eid) continue;
            int nid=np->snp[i].eql[0];
            AN_moveNode(np,nid,np->ndp[nid].pos+dr);
            AN_updatNodei(np,nid);
        }
        return AN_CMD_NORMAL;
    }
    if(isNext("adda") || isNext("addtoatom"))
    {
        const char str_help_adda[]="usage: adda|addtoatom eid0 eid [x [y [z]]]\n";
        int eid0, eid, n=0; vec3f p=vec3f(0,0,0);
        if(!getArg(2," %d %d",&eid0,&eid))
            dbgerrret(AN_CMD_NORMAL,"adda: Wrong arguments, at least 2 needed.\n %s",str_help_adda);
        getArg(3," %f %f %f",&p.x,&p.y,&p.z);
        const int sourceCount=np->sn;
        for(int i=0;i<sourceCount;i++)
        {
            if(np->snp[i].eid!=eid0) continue;
            int nid=np->snp[i].eql[0];
            vec3f p0=np->ndp[nid].pos;
            int res=AN_addatom(np,eid,np->mati*(p0+p),0);
            if(res<0)
            {
                dbgwarn("adda: failed add to atom %d: %s(%d), (%.4f, %.4f, %.4f)\n",
                        i,eid2str(np->ndp[nid].eid),np->ndp[nid].eid,p0.x,p0.y,p0.z);
            }
            else
                n+=res;
        }
        printf("adda: %d atoms added.\n",n);
        return AN_CMD_NORMAL;
    }
    
    if(isNext("addb")  || isNext("addtobond"))
    {
        const char str_help_addb[]="addb|addtobond: 在给定的两种元素的成键之间添加原子。\n"
        " 调用格式: addb|addtobond eida eidb eid [ra [-nd]]。其中：\n"
        "   eida,eidb：成键的两种元素，可以相同；\n"
        "   eid：新添加的原子元素；\n"
        "   ra：添加位置相对原子a的键长相对距离，比如ra=0.5表示正中间。\n"
        "   -nd: 开关选项，用于避免当eida与eidb相同时重复添加。否则，若添加位置不在中间附近，则会同时添加两个原子。\n"
        "   注意: 关于-nd开关，当ra接近0.5时相当于自动开启，因为两位置重合；\n"
        "         但对于非等价原子与自身的成键，由于对称性限制，该选项不生效（必定会同时添加两个原子）。\n";
        if(nextIsHelp()) { printf("%s", str_help_addb); return AN_CMD_NORMAL; }
        int eida, eidb, eid, n=0, m=0; float ra=0.5; int notDouble=0;
        if(!getArg(3," %d %d %d",&eida,&eidb,&eid))
            dbgerrret(AN_CMD_NORMAL,"addb: Wrong arguments, at least 3 needed.\n %s",str_help_addb);
        getArg(1," %f",&ra);
        if(isNext("-nd") || isNear(ra,0.5))
            notDouble=1;
        for(int i=0;i<np->sn;i++)
        {
            int nida=np->snp[i].eql[0];
            if(np->ndp[nida].eid!=eida) //检查a原子的元素是eida
                continue;
            vec3f posa=np->ndp[nida].pos;
            for(int li=0;li<np->ndp[nida].linkn;li++)
            {
                int nidb=np->ndp[nida].links[li].id;
                if(np->ndp[nidb].eid!=eidb) //检查b原子的元素是eidb
                    continue;
                if(notDouble && eida==eidb && np->ndp[nidb].sid<i) //跳过原子b编号小于a的情况，避免反序重复添加。
                    continue;
                vec3f pos=posa+np->ndp[nida].links[li].dr*ra;
                int res=AN_addatom(np,eid,np->mati*pos,0);
                if(res<0)
                {
                    int j=np->ndp[nidb].sid;
                    vec3f posn=np->mati*pos;
                    vec3f posb=np->ndp[nidb].pos;
                    dbginfo("addb: skip adding atom %s(%d), (%f %f %f) "
                            "between atom %d: %s(%d), (%.4f, %.4f, %.4f)"
                            "and atom %d: %s(%d), (%.4f, %.4f, %.4f)\n",
                            eid2str(eid),eid,posn.x, posn.y,posn.z,
                            i, eid2str(np->ndp[nida].eid),np->ndp[nida].eid,posa.x,posa.y,posa.z,
                            j, eid2str(np->ndp[nidb].eid),np->ndp[nidb].eid,posb.x,posb.y,posb.z);
                }
                else
                {
                    n+=res;
                    m++;
                }
            }
        }
        printf("addb: %d atoms added between %d non-equivalent bonds.\n",n,m);
        return AN_CMD_NORMAL;
    }
    if(isNext("addc") || isNext("addtocycle"))
    {
        fprintf(stderr,"addc/addtocycle is not implemented.\n");
        return AN_CMD_ERROR;
    }
    
    if(isNext("elesub"))
    {
        const char str_help_randsub[]="elesub: 按元素和（或）成键和（或）随机批量替换原子为其他类型。\n"
        " 调用格式：elesub eid eidnew [rat [bondlist]] [-sd]。其中：\n"
        "   eid指定源原子的元素类型，负值表示忽略元素类型，即任何原子；\n"
        "   eidnew指定替换成的目标元素，0表示删除;\n"
        "   rat指定替换数目或概率：大于0表示概率，大于等于1表示全部替换；小于0则表示只替换前-rat个，至少为1个；\n"
        "   bondlist指定源原子的成键列表，负值表示忽略成键；\n"
        "   -sd开关指定是否关心顺序，因为替换元素会改变成键列表，按成键替换时如果考虑该变化，则不同顺序会有不同结果；\n"
        "   提示：注意BONDLIST设置，因为替换原子不会修改成键，因此替换后可能会出现未知的成键类型，导致最终成键筛选时不通过。\n";
        if(nextIsHelp()) { printf("%s", str_help_randsub); return AN_CMD_NORMAL; }
        float rat=1.0;
        int eid, eidnew, bid=-1, bn=0, bp[MAXLINK], opt_sd=1;
        if(!getArg(2," %d %d",&eid,&eidnew))
            dbgerrret(AN_CMD_NORMAL,"elesub: Wrong arguments, at least 2 needed.\n %s",str_help_randsub);
        getArg(1," %f",&rat);
        int neighbor=0;
        while(getArg(1," %d",&neighbor)) {
            if(bn>=MAXLINK || neighbor>=ESN || neighbor<-1 || neighbor==0 || (neighbor<0 && bn>0)) return AN_CMD_ERROR;
            bp[bn++]=neighbor;
        }
        if(bn==1 && bp[0]==-1) bn=0;
        if(bn>0 && (eid<=0 || bp[0]<0)) return AN_CMD_ERROR;
        if(bn>0 && (bid=AN_bondlistGetID(eid,bn,bp))<0)
        {
            dbgerr("elesub: bondlist not found (%s(%d) -> ",eid2str(eid),eid);
            for(int i=0;i<bn;i++)
                dbgerrraw(" %s(%d)",eid2str(bp[i]),bp[i]);
            dbgerrraw("), please check setting: ADDBONDLIST.\n");
            return AN_CMD_ERROR;
        }
        if(isNext("-sd"))
            opt_sd=2;
        printf("%d %d %f %d %d\n",eid,eidnew,rat,bid,opt_sd);
        int rn=AN_randReplace(np,eid,eidnew,rat,bid,opt_sd);
        printf("elesub: Replaced %d non-equivalent atoms.\n",rn);
        return AN_CMD_NORMAL;
    }

    if(isNext("rm") || isNext("remove"))
    {
        int a;
        if(getArg(1," %d",&a))
        {
            if(a>=0 && a<np->sn)
            {
                AN_removeatom(np,a);
                printf("Node %d removed.\n",a);
                idSelected=-1;
            }
            else
                printf("[ERROR]cmd remove: node id out of range.\n");
        }
        else if(isLast())
        {
            if(idSelected>=0)
            {
                int sid=nid2sid(np,idSelected);
                AN_removeatom(np,sid);
                printf("Selected node %d(%d) removed.\n",idSelected,sid);
                idSelected=-1;
            }
            else
                printf("[ERROR]cmd remove: no selected node.\n");
        }
        else
            printf("[ERROR]cmd remove: Wrong arguments.\n");
        return AN_CMD_NORMAL;
    }

    if(isNext("link"))
    {
        float cutoff=BONDLENMAX; int mark=ISMARKCLUSTER;
        if(!isLast()) { if(!getArg(1," %f",&cutoff)) return AN_CMD_ERROR; mark=0; getArg(1," %d",&mark); if(!isLast()) return AN_CMD_ERROR; }
        return AN_calcnet(np,cutoff,mark)==0 ? AN_CMD_NORMAL : AN_CMD_ERROR;
    }
    if(isNext("linknear"))
        return AN_calcnet(np,-1,0)==0 ? AN_CMD_NORMAL : AN_CMD_ERROR;
    if(isNext("clearbonds"))
    {
        AN_removelinkall(np);
        AN_bondlistInit();
        for(int i=0;i<np->nn;++i) {np->ndp[i].blid=0;np->ndp[i].linkmax=LINKMAX[np->ndp[i].eid];}
        AN_clearcmp(np);
        return AN_CMD_NORMAL;
    }
    if(isNext("unlink"))
    {
        AN_removelinkall(np);
        return AN_CMD_NORMAL;
    }
    if(isNext("unlast"))
    {
        AN_removelinklast(np);
        return AN_CMD_NORMAL;
    }

    if(isNext("randpos"))
    {
        float r=1.0f;
        if(getArg(1," %f",&r) || PERTUBRANGE<0)
            AN_randpos(np,r);
        else
            AN_randpos(np,PERTUBRANGE);
        return AN_CMD_NORMAL;
    }
    
    if(isNext("randnet"))
    {
        int retryn=0; getArg(1," %d",&retryn);
        if(retryn<=0)
            return AN_getRandNet(np,&isStop);
        else
        {
            for(int i=0;i<=RANDPOSTRYMAX;i++)
            {
                int res=AN_getRandNet(np,&isStop);
                if(res==AN_CMD_NORMAL || res==AN_CMD_ERROR)
                    return res;
            }
            printf("AN_getRandNet() failed. %d times tried.\n",RANDPOSTRYMAX);
            return AN_CMD_FAILED;
        }
    }

    if(isNext("cell2res"))
    {
        char src[1024]={0},dst[1024]={0};
        if(getArg(1," %s",src))
        {
            if(isLast())
            {
                AN_cell2res(src,0);
                return AN_CMD_NORMAL;
            }
            else if( getArg(1," %s",dst) && isLast() )
            {
                AN_cell2res(src,dst);
                return AN_CMD_NORMAL;
            }
        }
        printf("[ERROR]cmd cell2res: Wrong arguments.\n");
        return AN_CMD_NORMAL;
    }

    if(isNext("findsym"))
    {
        float oldsymprec=SYMPREC; getArg(1," %f",&SYMPREC);
        if(!AN_tosymm(np))
        {
            AN_cmd(np,"linknear");
            printf("gid=%3d(%s) sys=%.5s sn=%d nn=%d latt=%.3f %.3f %.3f %.2f %.2f %.2f\n",
                   np->gid, AN_symname(np), AN_symsys(np)  ,np->sn,np->nn,np->a,np->b,np->c,np->r,np->s,np->t);
        }
        SYMPREC=oldsymprec;
        return AN_CMD_NORMAL;
    }
    
    if(isNext("makep1"))
    {
        AN_makeP1(np);
        return AN_CMD_NORMAL;
    }
    
    if(isNext("setgid"))
    {
        int gid=0;
        getArg(1," %d",&gid);
        if(np->sn==0)
        {
            dbgwarn("No atom found, reset lattice to %s anyway.\n",np->gp->glist[gid].system);
            AN_reset(np,np->mat,0,gid,1);
            return AN_CMD_NORMAL;
        }
        if(gid>0)
        {
            int res=AN_isInGID(np,gid);
            if(res>0)
            {
                res=AN_setGid(np,gid);
                printf("AN_setGid(%d)=%d\n",gid,res);
            }
            else
                printf("AN_isInGID(%d)=%d, failed.\n",gid,res);
        }
        else
        {
            for(gid=AN_symgn(np);gid>0;gid--)
            {
                int res=AN_isInGID(np,gid);
                if(res>0)
                    printf("AN_isInGID(%d)=%d\n",gid,res);
            }
        }
        return AN_CMD_NORMAL;
    }

    if(isNext("savegid"))
    {
        int gid;
        AN_NET *tmp=AN_dup(np);
        if(getArg(1," %d",&gid))
        {
            int res=AN_setGid(tmp,gid);
            if(res>0)
            {
                char path[1024];
                sprintf(path,"%s%c%s-sgid%d-sn%d-nn%d.cif",
                    tmp->fname,PATHSEPCHAR,tmp->fname,gid,tmp->sn,tmp->nn);
                my_mkdir(tmp->fname);
                AN_savev(tmp,posdat_auto,path);
                printf("savegid(%d)=%d, saved to %s\n",gid,res,path);
            }
            else
                printf("savegid(%d)=%d, failed.\n",gid,res);
        }
        else
        {
            for(gid=AN_symgn(np);gid>0;gid--)
            {
                AN_copy(np,tmp);
                int res=AN_setGid(tmp,gid);
                if(res>0)
                {
                    char path[1024];
                    sprintf(path,"%s%c%s-sgid%d-sn%d-nn%d.cif",
                        tmp->fname,PATHSEPCHAR,tmp->fname,gid,tmp->sn,tmp->nn);
                    my_mkdir(tmp->fname);
                    AN_savev(tmp,posdat_auto,path);
                    printf("savegid(%d)=%d, saved to %s\n",gid,res,path);
                }
            }
        }
        AN_free(tmp);
        return AN_CMD_NORMAL;
    }

    if(isNext("setlatt"))
    {
        float a=np->a, b=np->b, c=np->c;
        float r=np->r, s=np->s, t=np->t;
        getArg(6," %f %f %f %f %f %f",&a, &b, &c, &r, &s, &t);
        AN_setLCPara(np,a,b,c,r,s,t);
        AN_updatNodeAll(np);
        AN_updatLink(np); AN_clearcmp(np);
        printf("LATT set to:  %f %f %f %f %f %f\n",
            np->a,np->b,np->c,np->r,np->s,np->t);
        return AN_CMD_NORMAL;
    }

    if(isNext("scell"))
    {
        int n=1,m=1,l=1;
        getArg(6," %d %d %d",&n, &m, &l);
        return AN_superCell(np,np,n,m,l)?AN_CMD_FAILED:AN_CMD_NORMAL;
    }

    if(isNext("rlatt"))
    {
        mat3x3f mat=mat3x3f(1,0,0, 0,1,0, 0,0,1);
        getArg(9," %f %f %f %f %f %f %f %f %f",
                &mat.xv.x, &mat.xv.y, &mat.xv.z,
                &mat.yv.x, &mat.yv.y, &mat.yv.z,
                &mat.zv.x, &mat.zv.y, &mat.zv.z);
        return AN_redefLatt(np,np,mat)?AN_CMD_FAILED:AN_CMD_NORMAL;
    }
    
    if(isNext("checkcell")) //检查晶格
    {
        int res=AN_CMD_NORMAL, ismsg=ISHOWDETAIL; getArg(1," %d",&ismsg);
        if(AN_CMD_NORMAL!=(res=AN_checkanum(np,ismsg))) return res;//检查原子总数
        if(AN_CMD_NORMAL!=(res=AN_checkdens(np,ismsg))) return res;//检查密度
        if(AN_CMD_NORMAL!=(res=AN_checkrat(np,ismsg))) return res;//检查元素比例
        if(ismsg)dbginfo("checkcell ok.\n");
        return AN_CMD_NORMAL;
    }
    if(isNext("checknet")) //检查成键网络
    {
        int res=AN_CMD_NORMAL, ismsg=ISHOWDETAIL; getArg(1," %d",&ismsg);
        if(AN_CMD_NORMAL!=(res=AN_checkbondsym(np,ismsg))) return res;//如果成键不满足对称性
        if(AN_CMD_NORMAL!=(res=AN_checksatu(np,ismsg))) return res;//检查成键是否饱和
        if(AN_CMD_NORMAL!=(res=AN_checkDimen(np,ismsg))) return res;//检查维度
        if(AN_CMD_NORMAL!=(res=AN_checkring(np,ismsg))) return res;//检查环数
        search_netn++; //找到的原子网络记数
        if(ismsg)dbginfo("checknet ok.\n");
        return AN_CMD_NORMAL;
    }
    if(isNext("checkbond")) //检查键长键角
    {
        int res=AN_CMD_NORMAL, ismsg=ISHOWDETAIL; getArg(1," %d",&ismsg);
        if(AN_CMD_NORMAL!=(res=AN_checkbond(np,ismsg))) return res;//检查键长键角
        search_foundn++; //找到的结构数记数（含重复结构）
        if(ismsg)dbginfo("checkbond ok.\n");
        return AN_CMD_NORMAL;
    }
    if(isNext("checknew")) //检查是否是新结构（新结构会自动添加到结构库）
    {
        int res=AN_CMD_NORMAL, ismsg=ISHOWDETAIL; getArg(1," %d",&ismsg);
        if(AN_CMD_NORMAL!=(res=AN_checknew(np,1,ismsg))) return res;//检查是否是新结构
        if(AN_STAT==AN_SEARCH_STAT_SUCCEED) search_newn++; //新结构数记数
        if(ismsg)dbginfo("checknew ok.\n");
        return AN_CMD_NORMAL;
    }
    if(isNext("checkall")) //检查所有项目（会检查新结构并自动添加到结构库）
    {
        int res=AN_CMD_NORMAL, ismsg=ISHOWDETAIL; getArg(1," %d",&ismsg);
        if((res=AN_cmdv(np,"checkcell %d",ismsg))!=AN_CMD_NORMAL) return res;
        if((res=AN_cmdv(np,"checknet %d",ismsg))!=AN_CMD_NORMAL) return res;
        if((res=AN_cmdv(np,"checkbond %d",ismsg))!=AN_CMD_NORMAL) return res;
        if((res=AN_cmdv(np,"checknew %d",ismsg))!=AN_CMD_NORMAL) return res;
        if(ismsg)dbginfo("checkall ok.\n");
        return AN_CMD_NORMAL;
    }
    if(isNext("check")) //检查所有项目并显示结果（不会添加新结构到结构库）
    {
        AN_checkanum(np,1);
        AN_checkdens(np,1);
        AN_checkrat(np,1);
        AN_checkbondsym(np,1);
        AN_checksatu(np,1);
        int dim=AN_getDimen(np); dbginfo("Dimension: %d\n",dim);
        AN_checkDimen(np,1);
        char rstr[12]; AN_getRingStr(np,rstr); dbginfo("RingsStr: %s\n",rstr);
        AN_checkring(np,1);
        AN_checkbond(np,1);
        AN_genSname(np,1); dbginfo("FormatName: %s\n",np->sname);
        AN_checknew(np,0,1);
        dbginfo("All checks done.\n");
        return AN_CMD_NORMAL;
    }
    
    if(isNext("output"))
    {
        int isRegenSname=0;
        getArg(1," %d",&isRegenSname);
        return AN_output(np,isRegenSname);
    }
    
    if(isNext("mark"))
    {
        int res=AN_markCluster(np);
        printf("AN_markCluster=%d\n",res);
        return AN_CMD_NORMAL;
    }

    if(isNext("filter3d"))
    {
        const char dirorig[]="outorig";//原文件备份目录
        const char dirout[]="out3d";//筛选成功目录
        const char dirbad[]="outbad";//筛选失败目录
        //创建目录
        my_mkdir(dirorig);
        my_mkdir(dirout);
        my_mkdir(dirbad);
        char filepath[1024];//源文件路径
        while(!getOldestFile(LOADDIR,filepath))//获取文件路径
        {
            dbginfo("Reading file:\n %s\n",filepath);
            char filename[1024];//文件名（不含目录和后缀）
            path2name(filepath,filename,1);//去掉文件路径中的目录名和后缀，得到文件名本身
            if( !isExtName(filepath,"res") )//跳过非res文件
                continue;
            char outpath[1024];//输出位置
            if( AN_read(np,filepath))//如果读取失败
            {
                dbgwarn("can't open file: %s\n",filepath);
                my_CopyFile(filepath,dirbad);//将文件原样复制到输出目录
                continue;
            }
            else
            {
                //do_cmd("findsym");
                AN_calcnet(np,-1,0);
                int dm=AN_getDimen(np);
                if(dm==3)
                {
                    sprintf(outpath,"%s%c%s.res",dirout,PATHSEPCHAR,filename);
                    AN_save(np,posdat_auto,outpath);
                }
                else
                {
                    sprintf(outpath,"%s%c%s.res",dirbad,PATHSEPCHAR,filename);
                    AN_save(np,posdat_auto,outpath);
                    systemv("@echo > %s%c%s-D%d.log",dirbad,PATHSEPCHAR,filename,dm);//保存一个空文件作为标记
                }
            }
            my_MoveFile(filepath,dirorig);//将原文件移出
        }
        return AN_CMD_NORMAL;
    }

    if(isNext("cmp"))
    {
        static AN_NET *tmp1=AN_new(1,1,SPACEGROUP);
        static AN_NET *tmp2=AN_new(1,1,SPACEGROUP);
        char inputfile1[1024]={0}, inputfile2[1024]={0};
        if(!getArg(1," %s",inputfile1))
        {
            printf("Wrong arguments: No input file specified.\n");
            return AN_CMD_ERROR;
        }
        if(AN_read(tmp1,inputfile1))return AN_CMD_FAILED;
        AN_calcnet(tmp1,-1,0);
        AN_NET *tmp=np;
        if(getArg(1," %s",inputfile2))
        {
            if(AN_read(tmp2,inputfile2))return AN_CMD_FAILED;
            AN_calcnet(tmp2,-1,0);
            tmp=tmp2;
        }
        else
            AN_clearcmp(tmp);//清空可能有的对比结构用的信息
        int res=AN_cmp(tmp1,tmp);
        if(res==AN_CMP_SAME)
            printf("AN_cmp=%s, same.\n",AN_CMP_RESULT_STRING[res]);
        else if(res<AN_CMP_ERROR)
            printf("AN_cmp=%s, different.\n",AN_CMP_RESULT_STRING[res]);
        else
            printf("AN_cmp=%s, error.\n",AN_CMP_RESULT_STRING[res]);
        return AN_CMD_NORMAL;
    }
    
    if(isNext("msgon"))
    {
        SwitchStdOut(1);
        return AN_CMD_NORMAL;
    }
    if(isNext("msgoff"))
    {
        SwitchStdOut(0);
        return AN_CMD_NORMAL;
    }
    
    if(isNext("fscell"))
    {
        if(isNext("-unique")) return rg2::uniqueSupercells(*np,rg2::tokens(cmd+spos));
        const char fscell_hs[]="fscell: 搜索所有非等价超胞，满足设定的条件。参数选项：\n"
        "   -f: 指定原结构文件路径，忽略则使用当前载入的结构；\n"
        "   -o: 指定输出目录，忽略则使用scell_原文件名；\n"
        "   -amin: 指定原子数下限，忽略则使用参数ATOMNUM设定的最小值；\n"
        "   -amax: 指定原子数上限，忽略则使用参数ATOMNUM设定的最大值；\n"
        "   -cmin: 指定超胞倍数下限，忽略则不作限制；\n"
        "   -cmax: 指定超胞倍数上限，忽略则不作限制；\n"
        "   -2d: 指定2D结构的真空层方向，该方向上不扩胞，参数可以为1或2或3，分别对应a,b,c方向；\n"
        "        忽略时如果参数DIMENSION=2则默认在c方向；\n"
        "   -lc: 指定6个晶格常数范围，格式与参数文件中的LCPARA参数相同，设置为负值表示忽略。\n"
        "        忽略时使用LCPARA参数。比如： -lc 5-10 5-10 -1 90 90 30-90。\n"
        "   -depmax, -depmin: 设置扩胞矩阵元9个数字的最大值、最小值，用于控制超胞大小范围，忽略则按最大原子数允许的最大值；\n"
        "   -g: 指定对称群编号，用于按对称性去重，0表示不启用按对称去重；如果忽略则自动查找对称性；\n"
        "   -s: 指定晶系编号(1-7)，会去掉不满足的超胞，默认0表示不限制；7种晶系及对应的空间群范围分别为：\n"
        "       1: triclinic, 1-2;\n"
        "       2: monoclinic, 3-15;\n"
        "       3: orthorhombic, 16-74;\n"
        "       4: tetragonal, 75-142;\n"
        "       5: trigonal, 143-167;\n"
        "       6: hexagonal, 168-194;\n"
        "       7: cubic: 195-230;\n"
        "   -r: 是否去除格矢大小相同但反向的超胞的开关，0表示关闭，非0表示开启，默认开启；\n"
        "   -l: 是否只显示所有符合条件的超胞的扩胞矩阵、不输出具体结构，默认关闭；\n"
        "   -h: 显示此参数说明。\n";
        const char fscell_es[]="错误参数: %s！用选项-h显示参数说明。\n";
        const mat3x3f rtmat[]={
            mat3x3f(1,0,0, 0,1,0, 0,0,1),
            mat3x3f(0,1,0, 0,0,1, 1,0,0),
            mat3x3f(0,0,1, 1,0,0, 0,1,0),
            mat3x3f(1,0,0, 0,0,1, 0,1,0),
            mat3x3f(0,0,1, 0,1,0, 1,0,0),
            mat3x3f(0,1,0, 1,0,0, 0,0,1),
        }; //格矢轮换的等价变换矩阵
        const mat3x3f rvmat[]={
            mat3x3f(1,0,0, 0,1,0, 0,0,1),
            mat3x3f(-1,0,0, 0,-1,0, 0,0,1),
            mat3x3f(1,0,0, 0,-1,0, 0,0,-1),
            mat3x3f(-1,0,0, 0,1,0, 0,0,-1),
            mat3x3f(-1,0,0, 0,1,0, 0,0,1),
            mat3x3f(1,0,0, 0,-1,0, 0,0,1),
            mat3x3f(1,0,0, 0,1,0, 0,0,-1),
            mat3x3f(-1,0,0, 0,-1,0, 0,0,-1),
        }; //格矢反向等价变换矩阵
        //基底变换不影响对象，而同一组基底
        //同一个平行六面体的基矢有48种等价的表示：6种顺序调换+8种不同起点（3个方向颠倒）。
        static AN_NET *workp=AN_new(10,100,DEFSG); //工作指针
        std::vector<mat3x3f> sclist; //超胞的扩胞矩阵列表
        char filename[1024]={0}, outdir[1024]={0}, origname[1024], buf[1024];
        int anmax=ATOMNUMMAX, anmin=ATOMNUMMIN, cnmax=0, cnmin=0, tmpcnmax=0;;
        int gid=-1, lcsid=0;
        mat3x3f depmin=mat3x3f(0.0), depmax=mat3x3f(0.0);
        int isCheckRotLatt=1, isCheckInvLatt=1, isOnlyListSCMat=0, is2d=(DIMENSION==2)?3:0, isShowCheckRes=0;
        float lcmin[6], lcmax[6];
        memcpy(lcmin,LCPARAMIN,sizeof(LCPARAMIN[0])*6); if(is2d>0)lcmin[is2d-1]=-1;
        memcpy(lcmax,LCPARAMAX,sizeof(LCPARAMAX[0])*6); if(is2d>0)lcmax[is2d-1]=-1;
        while(!isLast()) //读取参数
        {
            if(nextIsHelp()){printf("%s\n",fscell_hs);return AN_CMD_NORMAL;}
            if(isNext("-f")){if(!getArg(1," %s",filename)){printf(fscell_es,"-f");return AN_CMD_ERROR;}continue;}
            if(isNext("-o")){if(!getArg(1," %s",outdir)){printf(fscell_es,"-o");return AN_CMD_ERROR;}continue;}
            if(isNext("-amin")){if(!getArg(1," %d",&anmin)){printf(fscell_es,"-amin");return AN_CMD_ERROR;}continue;}
            if(isNext("-amax")){if(!getArg(1," %d",&anmax)){printf(fscell_es,"-amax");return AN_CMD_ERROR;}continue;}
            if(isNext("-cmin")){if(!getArg(1," %d",&cnmin)){printf(fscell_es,"-cmin");return AN_CMD_ERROR;}continue;}
            if(isNext("-cmax")){if(!getArg(1," %d",&cnmax)){printf(fscell_es,"-cmax");return AN_CMD_ERROR;}continue;}
            if(isNext("-depmax")){if(!getArg(9," %f %f %f %f %f %f %f %f %f",
                                            &depmax.xv.x,&depmax.xv.y,&depmax.xv.z,
                                            &depmax.yv.x,&depmax.yv.y,&depmax.yv.z,
                                            &depmax.zv.x,&depmax.zv.y,&depmax.zv.z))
                {printf(fscell_es,"-depmax");return AN_CMD_ERROR;}continue;}
            if(isNext("-depmin")){if(!getArg(9," %f %f %f %f %f %f %f %f %f",
                                            &depmin.xv.x,&depmin.xv.y,&depmin.xv.z,
                                            &depmin.yv.x,&depmin.yv.y,&depmin.yv.z,
                                            &depmin.zv.x,&depmin.zv.y,&depmin.zv.z))
                {printf(fscell_es,"-depmin");return AN_CMD_ERROR;}continue;}
            if(isNext("-2d")){if(!getArg(1," %d",&is2d)){printf(fscell_es,"-2d");return AN_CMD_ERROR;}continue;}
            if(isNext("-lc")){for(int i=0;i<6;i++){getArg(1," %f",&lcmin[i]);if(!getArg(1,"-%f",&lcmax[i]))lcmax[i]=lcmin[i];}continue;}
            if(isNext("-g")){if(!getArg(1," %d",&gid)){printf(fscell_es,"-g");return AN_CMD_ERROR;}continue;}
            if(isNext("-s")){if(!getArg(1," %d",&lcsid) || lcsid<0 || lcsid>7){printf(fscell_es,"-s");return AN_CMD_ERROR;}continue;}
            if(isNext("-r")){if(!getArg(1," %d",&isCheckInvLatt)){printf(fscell_es,"-r");return AN_CMD_ERROR;}continue;}
            if(isNext("-l")){if(!getArg(1," %d",&isOnlyListSCMat)){printf(fscell_es,"-l");return AN_CMD_ERROR;}continue;}
            getArg(1," %s",buf);printf(fscell_es,buf);return AN_CMD_ERROR;
        }
        if(filename[0] && 0!=AN_read(np,filename)) //如果指定了结构文件名，则读取文件
        {
            dbgerr("无法打开文件: %s\n",filename);
            return AN_CMD_ERROR;
        }
        path2name(np->fname,origname,1); 
        if(gid<0) //如果未指定空间群，则查找对称性
        {
            if(AN_tosymm(np))
            {
                dbgerr("查找对称性失败: %s\n",np->fname);
                return AN_CMD_ERROR;
            }
            gid=np->gid;
        }
        //自动确定超胞深度（扩胞矩阵元的数字范围）
        tmpcnmax=anmax/np->nn; if(tmpcnmax<=0)tmpcnmax=1;
        if(isNearZero(depmax))depmax=mat3x3f(vec3f(tmpcnmax),vec3f(tmpcnmax),vec3f(tmpcnmax));
        switch(is2d)
        {
            case 1: depmax.yv.x=depmax.zv.x=depmax.xv.y=depmax.xv.z=0; depmax.xv.x=1; break;
            case 2: depmax.xv.y=depmax.zv.y=depmax.yv.x=depmax.yv.z=0; depmax.yv.y=1; break;
            case 3: depmax.xv.z=depmax.yv.z=depmax.zv.x=depmax.zv.y=0; depmax.zv.z=1; break;
        }
        if(isNearZero(depmin))depmin=-1*depmax;
        if(!outdir[0]) //如果未指定输出目录，则根据文件名自动生成
        {
            sprintf(outdir,"scell_%s",strlen(origname)>0?origname:"null");////输出目录名
            my_mkdir(outdir);//创建输出目录
        }
        //开始枚举所有可能的超胞
        unsigned long countn=0, sumn=0; //计数器
        mat3x3f depsum=depmax-depmin+mat3x3f(vec3f(1.0),vec3f(1.0),vec3f(1.0));
        sumn=depsum.xv.x*depsum.xv.y*depsum.xv.z*depsum.yv.x*depsum.yv.y*depsum.yv.z*depsum.zv.x*depsum.zv.y*depsum.zv.z;
        int isRefreshProgress=1;
        for(int m11=depmin.xv.x;m11<=depmax.xv.x;m11++)
        for(int m12=depmin.xv.y;m12<=depmax.xv.y;m12++)
        for(int m13=depmin.xv.z;m13<=depmax.xv.z;m13++)
        for(int m21=depmin.yv.x;m21<=depmax.yv.x;m21++)
        for(int m22=depmin.yv.y;m22<=depmax.yv.y;m22++)
        for(int m23=depmin.yv.z;m23<=depmax.yv.z;m23++)
        for(int m31=depmin.zv.x;m31<=depmax.zv.x;m31++)
        for(int m32=depmin.zv.y;m32<=depmax.zv.y;m32++)
        for(int m33=depmin.zv.z;m33<=depmax.zv.z;m33++)
        {
            countn++;
            if(isShowCheckRes || isRefreshProgress || countn%my_max(sumn/100,1)==0)
                printf("%s%d/%lu/%.0f%%%s",isShowCheckRes?"":"\r", sclist.size(),countn,(double)countn/sumn*100, isShowCheckRes?", ":"");
            isRefreshProgress=0;
            mat3x3f scmat=mat3x3f(m11,m12,m13,m21,m22,m23,m31,m32,m33);//扩胞矩阵
            float det=detmat3x3f(scmat); //扩胞矩阵行列式
            if(isShowCheckRes) {printf("smat={"); scmat.print("%f %f %f,"); printf("}, det=%f\n", det);}
            if(det<0) //混合积小于0（手系变化），跳过
                {if(isShowCheckRes)printf("混合积小于0（手系变化）\n"); continue;}
            if(isNearZero(det)) //混合积等于0（格矢共线、共面），跳过
                {if(isShowCheckRes)printf("混合积等于0（格矢共线、共面）\n"); continue;}
            if((cnmax>0 && det>cnmax) || (cnmin>0 && det<cnmin)) //检查超胞倍数
                {if(isShowCheckRes)printf("超胞倍数超过要求: det=%f, cnmax=%d, cnmin=%d\n", det, cnmax, cnmin); continue;}
            if(det*np->nn>anmax || det*np->nn<anmin) //检查原子数
                {if(isShowCheckRes)printf("原子数超过要求: an=%f, anmax=%d, anmin=%d\n", det*np->nn, anmax, anmin); continue;}
            mat3x3f lcmat=np->mat*scmat, pmat; //朝向标准化矩阵
            if(lcsid>0 && AdjustLCmat(lcsid,0.02,0.02,lcmat,pmat,DIMENSION==2)!=0) //检查晶系，要求原顺序正确
                {if(isShowCheckRes)printf("晶格不满足晶系要求（包括顺序）\n"); continue;}
            float lcp[6];
            Mat2LCPara(lcp,lcp+1,lcp+2,lcp+3,lcp+4,lcp+5,lcmat);
            int isLcOk=1; //检查晶格常数是否满足设定要求
            for(int i=0;i<6;i++)
                if(!((lcmin[i]<0 || lcp[i]>lcmin[i] || isNear(lcp[i],lcmin[i])) && 
                     (lcmax[i]<0 || lcp[i]<lcmax[i] || isNear(lcp[i],lcmax[i]))))
                    {isLcOk=0;break;}
            if(!isLcOk)
                {if(isShowCheckRes)printf("晶格常数不在LCPARA参数设定的范围内：%f %f %f %f %f %f\n", lcp[0], lcp[1], lcp[2], lcp[3], lcp[4], lcp[5]); continue;}
            int isDup=0;//检查是否与已有所有格子重复
            
            for(int i=0;i<(int)sclist.size();i++)
            {
                for(int opi=0;opi<(gid==0?1:AN_symopn(np));opi++) //如果gid不为0，则遍历所有对称操作
                for(int rti=0;rti<(isCheckRotLatt==0?1:6);rti++) //对于所有轮换操作
                for(int rvi=0;rvi<(isCheckInvLatt==0?1:8);rvi++) //对于所有翻转操作
                {
                    if(isNearZero(AN_symmat(np,opi)*scmat*rtmat[rti]*rvmat[rvi] - sclist[i]))
                    {
                        isDup=1;
                        break;
                    }
                }
            }
            if(isDup) //跳过重复的超胞
                {if(isShowCheckRes)printf("与其他超胞重复。判断标准包括包括对称性(%s)、格矢顺序轮换(%s)、格矢方向反转(%s)。\n",
                                            gid==0?"关闭":"开启", isCheckRotLatt==0?"关闭":"开启", isCheckInvLatt==0?"关闭":"开启"); continue;}
            printf("\r");
            sclist.push_back(scmat); //保存新超胞
            if(isOnlyListSCMat) //如果不需要保存结果，继续下一个
                continue;
            if(AN_redefLatt(np,workp,scmat))
            {
                dbgwarn("AN_redefLatt failed.\n");
                continue;
            }
            char str_scmat[1024];
            sprintf(str_scmat,"%g,%g,%g,%g,%g,%g,%g,%g,%g", scmat.xv.x,scmat.xv.y,scmat.xv.z,
                            scmat.yv.x,scmat.yv.y,scmat.yv.z, scmat.zv.x,scmat.zv.y,scmat.zv.z);
            //AN_appendTitle(workp,"-rlatt(%s)",str_scmat); 
            AN_savev(workp,posdat_auto,"%s/%s_anum%d-rlatt(%s)-%g.res",outdir,origname,workp->nn,str_scmat,det);
            printf("%s, %5.3f %5.3f %5.3f %5.3f %5.3f %5.3f\n",workp->title, workp->a, workp->b, workp->c, workp->r, workp->s, workp->t);
            isRefreshProgress=1;
        }
        printf("\ndone.\n");
        return AN_CMD_NORMAL;
    }
    
    if(isNext("fscell2"))
    {
        const char fscell_hs[]="fscell2: 生成结构的超胞，满足设定的条件。参数选项：\n"
        "   -f: 指定原结构文件路径，忽略则使用当前载入的结构；\n"
        "   -o: 指定输出目录，忽略则使用scell_原文件名；\n"
        "   -amin: 指定原子数下限，忽略则使用参数ATOMNUM设定的最小值；\n"
        "   -amax: 指定原子数上限，忽略则使用参数ATOMNUM设定的最大值；\n"
        "   -cmin: 指定超胞倍数下限，忽略则不作限制；\n"
        "   -cmax: 指定超胞倍数上限，忽略则不作限制；\n"
        "   -a -b -c: 分别是指定三个基矢方向的最大深度，默认值是8；\n"
        "   -g: 指定对称群编号，用于按对称性去重，0表示不启用按对称去重；如果忽略则自动查找对称性；\n"
        "   -s: 指定晶系编号(1-7)，会去掉不满足的超胞，默认0表示不限制；7种晶系及对应的空间群范围分别为：\n"
        "       1: triclinic, 1-2;\n"
        "       2: monoclinic, 3-15;\n"
        "       3: orthorhombic, 16-74;\n"
        "       4: tetragonal, 75-142;\n"
        "       5: trigonal, 143-167;\n"
        "       6: hexagonal, 168-194;\n"
        "       7: cubic: 195-230;\n"
        "   -r: 是否去除格矢大小相同但反向的超胞的开关，0表示关闭，非0表示开启，默认开启；\n"
        "   -l: 是否只显示所有符合条件的超胞的扩胞矩阵、不输出具体结构，默认关闭；\n"
        "   -h: 显示此参数说明。\n";
        const char fscell_es[]="错误参数: %s！用选项-h显示参数说明。\n";
        const mat3x3f rvmat[]={
            mat3x3f(1,0,0, 0,1,0, 0,0,1),
            mat3x3f(-1,0,0, 0,-1,0, 0,0,1),
            mat3x3f(1,0,0, 0,-1,0, 0,0,-1),
            mat3x3f(-1,0,0, 0,1,0, 0,0,-1),
            mat3x3f(1,0,0, 0,-1,0, 0,0,-1),
        }; //格矢反向等价变换矩阵
        static AN_NET *workp=AN_new(10,100,DEFSG); //工作指针
        std::vector<mat3x3f> sclist; //超胞的扩胞矩阵列表
        char filename[1024]={0}, outdir[1024]={0}, origname[1024], buf[1024];
        int anmax=ATOMNUMMAX, anmin=ATOMNUMMIN, cnmax=0, cnmin=0;
        int depa=2, depb=2, depc=2, gid=-1, lcsid=0;
        int isCheckInvLatt=1, isOnlyListSCMat=0;
        while(!isLast()) //读取参数
        {
            if(nextIsHelp()){printf("%s\n",fscell_hs);return AN_CMD_NORMAL;}
            if(isNext("-f")){if(!getArg(1," %s",filename)){printf(fscell_es,"-f");return AN_CMD_ERROR;}continue;}
            if(isNext("-o")){if(!getArg(1," %s",outdir)){printf(fscell_es,"-o");return AN_CMD_ERROR;}continue;}
            if(isNext("-amin")){if(!getArg(1," %d",&anmin)){printf(fscell_es,"-amin");return AN_CMD_ERROR;}continue;}
            if(isNext("-amax")){if(!getArg(1," %d",&anmax)){printf(fscell_es,"-amax");return AN_CMD_ERROR;}continue;}
            if(isNext("-cmin")){if(!getArg(1," %d",&cnmin)){printf(fscell_es,"-cmin");return AN_CMD_ERROR;}continue;}
            if(isNext("-cmax")){if(!getArg(1," %d",&cnmax)){printf(fscell_es,"-cmax");return AN_CMD_ERROR;}continue;}
            if(isNext("-a")){if(!getArg(1," %d",&depa)){printf(fscell_es,"-a");return AN_CMD_ERROR;}continue;}
            if(isNext("-b")){if(!getArg(1," %d",&depb)){printf(fscell_es,"-b");return AN_CMD_ERROR;}continue;}
            if(isNext("-c")){if(!getArg(1," %d",&depc)){printf(fscell_es,"-c");return AN_CMD_ERROR;}continue;}
            if(isNext("-g")){if(!getArg(1," %d",&gid)){printf(fscell_es,"-g");return AN_CMD_ERROR;}continue;}
            if(isNext("-s")){if(!getArg(1," %d",&lcsid) || lcsid<0 || lcsid>7){printf(fscell_es,"-s");return AN_CMD_ERROR;}continue;}
            if(isNext("-r")){if(!getArg(1," %d",&isCheckInvLatt)){printf(fscell_es,"-r");return AN_CMD_ERROR;}continue;}
            if(isNext("-l")){if(!getArg(1," %d",&isOnlyListSCMat)){printf(fscell_es,"-l");return AN_CMD_ERROR;}continue;}
            getArg(1," %s",buf);printf(fscell_es,buf);return AN_CMD_ERROR;
        }
        if(filename[0] && 0!=AN_read(np,filename)) //如果指定了结构文件名，则读取文件
        {
            dbgerr("无法打开文件: %s\n",filename);
            return AN_CMD_ERROR;
        }
        path2name(np->fname,origname,1);
        if(gid<0) //如果未指定空间群，则查找对称性
        {
            if(AN_tosymm(np))
            {
                dbgerr("查找对称性失败: %s\n",np->fname);
                return AN_CMD_ERROR;
            }
            gid=np->gid;
        }
        if(!outdir[0]) //如果未指定输出目录，则根据文件名自动生成
        {
            sprintf(outdir,"scell_%s",origname);////输出目录名
            my_mkdir(outdir);//创建输出目录
        }
        //开始枚举所有可能的超胞
        int countn=0;
        for(int m11=-depa;m11<=depa;m11++)
        for(int m12=-depb;m12<=depb;m12++)
        for(int m13=-depc;m13<=depc;m13++)
        for(int m21=-depa;m21<=depa;m21++)
        for(int m22=-depb;m22<=depb;m22++)
        for(int m23=-depc;m23<=depc;m23++)
        for(int m31=-depa;m31<=depa;m31++)
        for(int m32=-depb;m32<=depb;m32++)
        for(int m33=-depc;m33<=depc;m33++)
        {
            countn++;
            mat3x3f scmat=mat3x3f(m11,m12,m13,m21,m22,m23,m31,m32,m33);//扩胞矩阵
            float det=detmat3x3f(scmat); //扩胞矩阵行列式
            mat3x3f lcmat=np->mat*scmat; //超胞基矢
            mat3x3f pmat; //朝向标准化矩阵
            if(det<0) //混合积小于0（手系变化），跳过
                continue;
            if(isNearZero(det)) //混合积等于0（格矢共线、共面），跳过
                continue;
            if((cnmax>0 && det>cnmax) || (cnmin>0 && det<cnmin)) //检查超胞倍数
                continue;
            if(det*np->nn>anmax || det*np->nn<anmin) //检查原子数
                continue;
            if(lcsid>0 && AdjustLCmat(lcsid,0.02,0.02,lcmat,pmat,np->gp==getsgp(LAYERGROUP))<0) //检查晶系
                continue;
            int isDup=0;//检查是否与已有所有格子重复
            for(int i=0;i<(int)sclist.size();i++)
            {
                for(int opi=0;opi<(gid==0?1:AN_symopn(np));opi++) //如果gid不为0，则遍历所有对称操作
                {
                    for(int rvi=0;rvi<(isCheckInvLatt?5:1);rvi++) //如果gid不为0，则遍历所有对称操作
                    if(isNearZero(AN_symmat(np,opi)*rvmat[rvi]*scmat - sclist[i]))
                    {
                        isDup=1;
                        break;
                    }
                }
            }
            if(isDup) //跳过重复的超胞
                continue;
            printf("%d/%d: %g %g %g  %g %g %g  %g %g %g\n",
                   sclist.size(),countn,
                   scmat.xv.x,scmat.xv.y,scmat.xv.z,
                   scmat.yv.x,scmat.yv.y,scmat.yv.z,
                   scmat.zv.x,scmat.zv.y,scmat.zv.z);
            sclist.push_back(scmat); //保存新超胞
            if(isOnlyListSCMat) //如果不需要保存结果，继续下一个
                continue;
            if(AN_redefLatt(np,workp,scmat))
            {
                dbgwarn("AN_redefLatt failed.\n");
                continue;
            }
            AN_appendTitle(workp,"-rlatt(%g,%g,%g,%g,%g,%g,%g,%g,%g)",
                            scmat.xv.x,scmat.xv.y,scmat.xv.z,
                            scmat.yv.x,scmat.yv.y,scmat.yv.z,
                            scmat.zv.x,scmat.zv.y,scmat.zv.z);
            AN_savev(workp,posdat_auto,"%s/%s_anum%d-rlatt(%g,%g,%g,%g,%g,%g,%g,%g,%g)-%g.res",
                                outdir,origname,workp->nn,
                                scmat.xv.x,scmat.xv.y,scmat.xv.z,
                                scmat.yv.x,scmat.yv.y,scmat.yv.z,
                                scmat.zv.x,scmat.zv.y,scmat.zv.z,
                                det);
        }
        return AN_CMD_NORMAL;
    }
    
    if(isNext("fesub"))
    {
        const char fesub_hs[]="fesub: 进行元素替换，搜索所有非等价的替换。\n"
        "用法: fesub eid1 eid2 [n] [选项]。将会把元素eid1替换为元素eid2，替换n个原子。其中：\n"
        "      如果eid1为0，则表示任意元素；如果eid2为0，则表示删除。\n"
        "      如果n忽略，则搜索所有可能（全排列）。\n"
        "可选选项：\n"
        "   -f: 指定原结构文件路径，忽略则使用当前载入的结构；\n"
        "   -o: 指定输出目录，忽略则使用esub_原文件名；\n"
        "   -l: 不进行去重复，仅列出所有可能替换结果（默认会进行去重）。\n"
        "   -h: 显示此参数说明。\n"
        "注意：1、替换时会考虑对称性，可以先用makep1或setgid修改对称性；\n"
        "      2、除了结构去重复，不会对结果进行筛选（比如成键等），如果需要，请用模式6单独进行；\n"
        "      3、如果重复结构也需要输出，可通过设置参数REPEATCHECK=0跳过结构对比。\n";
        const char fesub_es[]="错误参数: %s！用选项-h显示参数说明。\n";
        int eid1=-1, eid2=-1, sn=-1, isList=0, countn=0;
        char filename[1024]={0}, outdir[1024]={0}, origname[1024], buf[1024];
        if(nextIsHelp()){printf("%s\n",fesub_hs);return AN_CMD_NORMAL;}
        getArg(2,"%d %d",&eid1,&eid2);
        if(eid1<0){printf(fesub_es,"eid1");return AN_CMD_ERROR;}
        if(eid2<0){printf(fesub_es,"eid2");return AN_CMD_ERROR;}
        getArg(1,"%d",&sn);
        while(!isLast()) //读取参数
        {
            if(nextIsHelp()){printf("%s\n",fesub_hs);return AN_CMD_NORMAL;}
            if(isNext("-f")){if(!getArg(1," %s",filename)){printf(fesub_es,"-f");return AN_CMD_ERROR;}continue;}
            if(isNext("-o")){if(!getArg(1," %s",outdir)){printf(fesub_es,"-o");return AN_CMD_ERROR;}continue;}
            if(isNext("-n")){if(!getArg(1," %d",&sn)){printf(fesub_es,"-n");return AN_CMD_ERROR;}continue;}
            if(isNext("-l")){if(!getArg(1," %d",&isList)){printf(fesub_es,"-l");return AN_CMD_ERROR;}continue;}
            getArg(1," %s",buf);printf(fesub_es,buf);return AN_CMD_ERROR;
        }
        if(filename[0] && 0!=AN_read(np,filename)) //如果指定了结构文件名，则读取文件
        {
            dbgerr("无法打开文件: %s\n",filename);
            return AN_CMD_ERROR;
        }
        path2name(np->fname,origname,1); 
        if(!outdir[0]) //如果未指定输出目录，则根据文件名自动生成
        {
            sprintf(outdir,"fesub_%d_%d_%d_%s",eid1,eid2,sn,
                    strlen(origname)>0?origname:"null");////输出目录名
            my_mkdir(outdir);//创建输出目录
        }
        AN_NET *orgp=AN_new(10,100,DEFSG); AN_copy(np,orgp);//备份原结构
        AN_NET *workp=AN_new(10,100,DEFSG); AN_copy(np,workp);//工作结构模板
        AN_removelinkall(workp); //为提高效率，删除所有成键，后续可考虑
        std::vector<int> sp; //统计待替换原子的序号列表
        for(int i=0;i<workp->sn;i++)
            if(eid1==0 || workp->snp[i].eid==eid1)
                sp.push_back(i);
        if(sp.size()==0)
        {
            printf("结构中不包含元素%s(%d)！\n", eid2str(eid1),eid1);
            return AN_CMD_ERROR;
        }
        if(sn>0 && (int)sp.size()<sn)
        {
            printf("结构中%s(%d)原子个数%d小于给定替换个数%d！\n", 
                   eid2str(eid1),eid1,sp.size(),sn);
            return AN_CMD_ERROR;
        }
        int n0=(sn>0)?sn:1, ni=(sn>0)?sn:sp.size();
        for(int r=n0; r<=ni; r++) //开始穷举从neid1个原子中替换r个原子的所有可能
        {
            int cnr=comb_num(sp.size(),r); //获取组合数C(n,r)
            printf("组合数C(%d,%d)=%d, 正在分配空间...\n",sp.size(),r,cnr);
            int *cnrp=(int *)malloc(sizeof(int)*cnr*r);//组合数列表
            printf("正在生成组合列表...\n");
            comb_list(sp.size(),r,cnrp);//生成组合数列表
            printf("开始处理结构：\n");
            countn=0;
            for(int i=0;i<cnr;i++) //对于每一组组合
            {
                printf("组合%d/%d: ", i+1,cnr);
                AN_copy(workp,np);//复制原结构
                for(int j=0;j<r;j++) //对于该组中每个原子
                {
                    int sid1=sp[cnrp[i*r+j]]; //获取该原子的序号
                    //AN_removelinks(np,sid1);//移除该原子成键，避免出错
                    AN_replaceAtom(np,sid1,eid2,0); //替换元素
                    printf(" %d", sid1);
                }
                printf("\n");
                if(eid2==0) //如果替换元素为0，表示删除：这里必须分两步，先标记应删除原子序号为0，再删除所有标记的原子，否则原子编号发生变化
                for(int j=0;j<np->sn;j++)
                {
                    if(np->snp[j].eid==0)
                    {
                        AN_removeatom(np,j); //删除原子
                        j--;//因为原子被删除，序号递减
                    }
                }
                //AN_updatBlidAll(np); //更新连接
                if(AN_CMD_NORMAL==AN_checknew(np,1,ISHOWDETAIL))
                {
                    countn++;
                    np->libid=AN_add2lib(np);//添加到到结构库，记录索引（从1开始）
                    printf("新结构(%d/%d/%d)：%s\n", countn,i+1,cnr, np->sname);
                    AN_savev(np,posdat_auto,"%s/%s_%s_%d-%d_C(%d,%d)_i%d.cif",
                             outdir,np->sname,origname,eid1,eid2,sp.size(),r,i+1);
                }
            }
        }
        AN_copy(orgp,np);//恢复原结构
        return AN_CMD_NORMAL;
    }
    
    if(isNext("conv"))
    {
        if(AN_toconv(np))
        {
            dbgerr("Failed refine_cell.\n");
            return AN_CMD_FAILED;
        }
        else
            return AN_CMD_NORMAL;
    }
    
    if(isNext("prim"))
    {
        if(AN_toprim(np))
        {
            dbgerr("Failed refine_cell.\n");
            return AN_CMD_FAILED;
        }
        else
            return AN_CMD_NORMAL;
    }
    
    if(isNext("symm"))
    {
        if(AN_tosymm(np))
        {
            dbgerr("Failed refine_cell.\n");
            return AN_CMD_FAILED;
        }
        else
        {
            printf("gid=%3d(%s) sys=%.5s sn=%d nn=%d latt=%.3f %.3f %.3f %.2f %.2f %.2f\n",
                   np->gid, AN_symname(np), AN_symsys(np)  ,np->sn,np->nn,np->a,np->b,np->c,np->r,np->s,np->t);
            return AN_CMD_NORMAL;
        }
    }
    
    if(isNext("isinbz"))
    {
        vec3f kpos, kpos1;
        const BZ_DAT* bzp=getBZdat(np->mat);
        getArg(3," %f %f %f",&kpos.x,&kpos.y,&kpos.z);
        kpos1=isNext("-car")?kpos:bzp->matr*kpos;
        printf("k point (%g,%g,%g) is %sin first BZ.\n",kpos.x,kpos.y,kpos.z,isinBZ(bzp,kpos1,1.0)?"":"not ");
        return AN_CMD_NORMAL;
    }
    if(isNext("kpgrid"))
    {
        const char optstr[]="Generate K points grid file according to reduced brillouin zone.\n"
        "options:\n"
        "  -na XXX, -nb XXX, -nc XXX:\n"
        "       set grid number as XXX in direction a or b or c, default: 101;\n"
        "  -ne XXX:\n"
        "       set grid number by interval XXX, minus means ignore, default: -1.0;\n"
        "  -ra XXX YYY, -rb XXX YYY, -rc XXX YYY:\n"
        "       limit in range [XXX,YYY] in direction a or b or c, default: [-1,1];\n"
        "  -r RRR [XXX YYY ZZZ]:\n"
        "       limit in a sphere with radius of RRR and centered at (XXX,YYY,ZZZ), minus radius means ignore, default: -1 (0,0,0);\n"
        "  -sc CCC:\n"
        "       scaling by CCC to include high symmetry points at the border, default: 1.0;\n"
        "  -car:\n"
        "       specify outputing cartesian coordinates, defaule: reciprocal coordinates.\n"
        "  -o filename:\n"
        "       set output file name, default: KPOINTSgrid.\n";
        int na=101,nb=101,nc=101;
        float ne=-1.0, scale=1.0;
        float amin=-1,bmin=-1,cmin=-1;
        float amax=1,bmax=1,cmax=1;
        float cr=-1,cx=0,cy=0,cz=0;
        int isCartesian=0;
        char outfile[128]="KPOINTSgrid";
        while(!isLast())
        {
            if(nextIsHelp())
            {
                printf("%s\n",optstr);
                return AN_CMD_NORMAL;
            }
            if(!((isNext("-na") && getArg(1," %d",&na)) ||
                 (isNext("-nb") && getArg(1," %d",&nb)) ||
                 (isNext("-nc") && getArg(1," %d",&nc)) ||
                 (isNext("-ne") && getArg(1," %f",&ne)) ||
                 (isNext("-ra") && getArg(2," %f %f",&amin,&amax)) ||
                 (isNext("-rb") && getArg(2," %f %f",&bmin,&bmax)) ||
                 (isNext("-rc") && getArg(2," %f %f",&cmin,&cmax)) ||
                 (isNext("-r") && getArg(1," %f",&cr) && (getArg(3," %f %f %f",&cx,&cy,&cz) || 1)) ||
                 (isNext("-sc") && getArg(1," %f",&scale)) ||
                 (isNext("-car") && ((isCartesian=1) || 1)) ||
                 (isNext("-o") && getArg(1," %s",outfile))
                 ))
            {
                printf("Wrong arguments, options:\n%s\n",optstr);
                return AN_CMD_ERROR;
            }
        }
        const BZ_DAT* bzp=getBZdat(np->mat);
        printf("%d\n",bzp->cn);
        if(amax<amin){float tmp=amax;amax=amin;amin=tmp;}
        if(bmax<bmin){float tmp=bmax;bmax=amin;bmin=tmp;}
        if(cmax<cmin){float tmp=cmax;cmax=cmin;cmin=tmp;}
        if(ne>0)
        {
            na=(int)((amax-amin)*bzp->matr.xv.len()/ne);
            nb=(int)((bmax-bmin)*bzp->matr.yv.len()/ne);
            nc=(int)((cmax-cmin)*bzp->matr.zv.len()/ne);
        }
        if(isNearZero(amax-amin) || na==0)na=1;
        if(isNearZero(bmax-bmin) || nb==0)nb=1;
        if(isNearZero(cmax-cmin) || nc==0)nc=1;
        vector<vec3f> kp;
        float sa=(na>1)?(amax-amin)/(na-1):(amax-amin);
        float sb=(nb>1)?(bmax-bmin)/(nb-1):(bmax-bmin);
        float sc=(nc>1)?(cmax-cmin)/(nc-1):(cmax-cmin);
        vec3f cp=vec3f(cx,cy,cz);
        for(int i=0;i<na;i++)
        for(int j=0;j<nb;j++)
        for(int k=0;k<nc;k++)
        {
            vec3f kpos=vec3f(i*sa+amin,j*sb+bmin,k*sc+cmin);
            if(cr>0 && (bzp->matr*(kpos-cp)).len()>cr)
                continue;
            if(isinBZ(bzp,bzp->matr*kpos,scale))
            {
                if(isCartesian)kpos=bzp->matr*kpos*2;
                kp.push_back(kpos);
                if(i%(na/100+1)==0 && j%(nb/100+1)==0 && k%(nc/100+1)==0)
                    printf("\r%u",kp.size());
            }
        }
        printf("\n");
        printf("saving to file: %s.\n",outfile);
        FILE *fp=fopen(outfile,"w+");
        if(!fp){printf("Can't open K mesh file for writing: %s.\n",outfile);return AN_CMD_ERROR;}
        fprintf(fp,"Generated by bzgrid");
        fprintf(fp,", grid num: %d*%d*%d",na,nb,nc);
        fprintf(fp,", range: (%g,%g)*(%g,%g)*(%g,%g)",amin,amax,bmin,bmax,cmin,cmax);
        if(cr>0)fprintf(fp,", center: (%g,%g,%g), radius: %g",cx,cy,cz,cr);
        fprintf(fp,"\n");
        fprintf(fp,"%d\n",kp.size());
        if(isCartesian)
            fprintf(fp,"Cartesian\n");
        else
            fprintf(fp,"Reciprocal\n");
        for(int i=0;i<(int)kp.size();i++)
            fprintf(fp,"%f %f %f  1\n",kp[i].x,kp[i].y,kp[i].z);
        fclose(fp);
        printf("saved to file: %s.\n",outfile);
        return AN_CMD_NORMAL;
    }
    if(isNext("getvdir"))
    {
        double prec=3.0;
        getArg(1," %lf",&prec);
        vec3f v1=vec3f(0.0),v2=vec3f(0.0);
        int d=AN_getVacuDir(np,&v1,&v2,prec);
        printf("%d",d);
        if(d==2 || d==1) printf("; %f %f %f",v1.x,v1.y,v1.z);
        if(d==1) printf("; %f %f %f",v2.x,v2.y,v2.z);
        printf("\n");
        return AN_CMD_NORMAL;
    }
    
    if(isNext("setvacu"))
    {
        const char optstr[]="setvacu [x] [选项]: 设置二维结构的层间距为x（默认是10A）。"
        "假定结构平面在某两个格矢平面内。可用选项：\n"
        "\t -h, -help, --help: 显示此信息;\n"
        "\t x: 真空层厚度（单位 Å，默认 10），按位置输入数值。\n"
        "\t -t: 计算真空层时忽略层厚(即直接以层法向的周期长度为真空层厚度);\n"
        "\t -c: 是否正交化，使第三个格矢垂直于结构。\n";
        float vacu=10.0;//真空层大小
        int isNoThick=0;//是否考虑结构层厚
        int isOrth=0;//是否正交化
        while(!isLast())
        {
            if(nextIsHelp())
            {
                printf("%s\n",optstr);
                return AN_CMD_NORMAL;
            }
            if(!((getArg(1," %f",&vacu)) ||
                (isNext("-t") && (isNoThick=1)) ||
                (isNext("-c") && (isOrth=1))
                 ))
            {
                printf("命令参数错误:\n%s\n",optstr);
                return AN_CMD_ERROR;
            }
        }
        if(AN_setLayerVacu(np,vacu,!isNoThick,isOrth))
            return AN_CMD_FAILED;
        else
            return AN_CMD_NORMAL;
    }
    
    if(isNext("setlayerdir"))
    {
        const char optstr[]="命令setlayerdir: 设置二维结构的朝向。"
        "假定结构平面在某两个格矢平面内。可用选项：\n"
        "\t -h, -help, --help: 显示此信息;\n"
        "\t -a|-b|-c: 设置真空层朝向格矢a或b或c；默认为c，即结构层在ab平面内。\n"
        "\t -p prec: 坐标精度 prec，默认值 0.001。\n";
        double prec=0.001;
        int tdir=4;
        while(!isLast())
        {
            if(nextIsHelp())
            {
                printf("%s\n",optstr);
                return AN_CMD_NORMAL;
            }
            if(!((isNext("-a") && (tdir=1)) ||
                 (isNext("-b") && (tdir=2)) ||
                 (isNext("-c") && (tdir=4)) ||
                 (isNext("-p") && getArg(1," %lf",&prec))
                 ))
            {
                printf("Wrong arguments, options:\n%s\n",optstr);
                return AN_CMD_ERROR;
            }
        }
        vec3f v1,v2;
        int res=AN_getVacuDir(np,&v1,&v2,prec);
        if(res!=2)
        {
            printf("Not 2D structure! res=%d\n",res);
            return AN_CMD_ERROR;
        }
        v1=norm(np->mati*v1);
        int sdir=isNearZero(v1-vec3f(1,0,0),prec)+isNearZero(v1-vec3f(-1,0,0),prec)+
            isNearZero(v1-vec3f(0,1,0),prec)*2+isNearZero(v1-vec3f(0,-1,0),prec)*2+
            isNearZero(v1-vec3f(0,0,1),prec)*4+isNearZero(v1-vec3f(0,0,-1),prec)*4;
        switch(sdir+tdir*8)
        {
            case 1+8*1: case 2+8*2: case 4+8*4: return AN_CMD_NORMAL;//原朝向已经是目标朝向
            case 1+8*2: case 2+8*1: return AN_cmd(np,"rlatt 0 1 0  1 0 0  0 0 -1"); //原朝向为a而目标朝向为b，或反之，则交换ab
            case 1+8*4: case 4+8*1: return AN_cmd(np,"rlatt 0 0 1  0 -1 0  1 0 0"); //原朝向为a而目标朝向为c，或反之，则翻转ac
            case 2+8*4: case 4+8*2: return AN_cmd(np,"rlatt -1 0 0  0 0 1  0 1 0"); //原朝向为b而目标朝向为c，或反之，则翻转bc
            default: printf("Direction not aligned with lattice: %f %f %f\n",v1.x,v1.y,v1.z);return AN_CMD_FAILED;
        }
    }
    
    if(isNext("getcellvol"))
    {
        printf(" %f\n",fabs(detmat3x3f(np->mat)));
        return AN_CMD_NORMAL;
    }
    
    if(isNext("isprimgid"))
    {
        int gid=0;
        if(!getArg(1," %d",&gid))
        {
            if(!np)
            {
                dbgerr("ispolar: No space group specified.\n");
                return AN_CMD_ERROR;
            }
            STRUCELL * cp=AN_net2symcell(np);
            if(!cp)
            {
                dbgerr("ispolar: Failed findsym.\n");
                return AN_CMD_ERROR;
            }
            gid=cp->gid;
            strucell_free(cp);
        }
        int res=isPrimCellSpaceGroup(gid);
        if(res>=0)
            printf(res?" Yes\n":" No\n");
        return AN_CMD_NORMAL;
    }
    
    if(isNext("listprimgid"))
    {
        int oldGIDNUM=GIDNUM;
        int oldGIDLIST0=GIDLIST[0];
        for(int gid=1;gid<=230;gid++)
        {
            GIDNUM=1;
            GIDLIST[0]=gid;
            int cn=0;
            for(int i=0;i<10;i++)
            {
                AN_randnet(np,1);
                AN_cmd(np,"prim");
                float volprim=fabs((np->mat.xv&np->mat.yv)*np->mat.zv);
                AN_cmd(np,"conv");
                float volconv=fabs((np->mat.xv&np->mat.yv)*np->mat.zv);
                if(fabs(volprim-volconv)<0.01)
                    cn++;
            }
            printf("gid=%d, cn=%d\n",gid,cn);
        }
        GIDNUM=oldGIDNUM;
        GIDLIST[0]=oldGIDLIST0;
        return AN_CMD_NORMAL;
    }
    
    if(isNext("rlink"))
    {
        for(int i=0;i<np->sn;i++)
        {
            int nidi=np->snp[i].eql[0];
            for(int tn=0;tn<20;tn++)
            {
                if(np->ndp[nidi].linkn>=np->ndp[nidi].linkmax)
                    break;
                int j=rand()%np->nn, ki=rand()%3-1, kj=rand()%3-1, kk=0;
                if(j==nidi && ki==0 && kj==0 && kk==0) continue;
                AN_linkatomsym(np,i,np->ndp[j].sid,np->ndp[j].opi,vec3f(ki,kj,kk));
            }
        }
        return AN_CMD_NORMAL;
    }
    
    if(isNext("xydat"))
    {
        string fmtstr(const char *fmt,...);
        const char xydat_hs[]="xydat: 输出二维原子、成键坐标，用于作图。\n"
        "用法: xydat [选项] [路径]。\n"
        "   路径: 指定输出文件名，可选，默认为xy.dat；\n"
        "可选选项：\n"
        "   -h: 显示此参数说明。\n";
        char xydatpath[1024]="xy.dat";
        while(!isLast()) //读取参数
        {
            if(nextIsHelp()){printf("%s\n",xydat_hs);return AN_CMD_NORMAL;}
            getArg(1," %s",xydatpath);
        }
        FILE *fp=fopen(xydatpath,"w");
        if(!fp)
        {
            printf("Can't open output file: %s\n",xydatpath);
            return AN_CMD_ERROR;
        }
        
        vector<vector<string> > xydat; //记录数据表格的二维数组（每个元素为字符串形式的一个xy坐标）
        int maxln=1; //记录最大条目长度
        vector<int> mka(np->nn,0); //标记已输出原子
        for(int i=0;i<np->nn;i++) //输出原子坐标，每列一种元素
        {
            if(mka[i])continue;
            int eid=np->ndp[i].eid;
            vector<string> t(1,fmtstr("%8s_x %8s_y",eid2str(eid),eid2str(eid))); //表头
            for(int j=i;j<np->nn;j++)
            {
                if(mka[j] || np->ndp[j].eid!=eid)continue;
                t.push_back(fmtstr("%10.4f %10.4f",np->ndp[j].pos.x, np->ndp[j].pos.y));
                mka[j]=1;
            }
            maxln=my_max((int)t.size(), maxln);
            xydat.push_back(t);
        }
        
        vector<vector<int> > mkb(np->nn,vector<int>(MAXLINK,0)); //记录已输出的成键
        for(int i=0;i<np->nn;i++) //输出成键坐标，每列一种成键，每个成键由两行一对xy坐标和一个空行组成
        for(int j=0;j<np->ndp[i].linkn;j++) //对于i原子的每个键j
        {
            if(mkb[i][j])continue;
            int ib=np->ndp[i].links[j].id; //获取成键对面的原子编号
            int eida=np->ndp[i].eid, eidb=np->ndp[ib].eid; //获取两个原子的元素类型
            string s=fmtstr("%s->%s", eid2str(eida), eid2str(eidb));
            vector<string> t(1,fmtstr("%8s_x %8s_y",s.c_str(), s.c_str())); //表头
            for(int ii=i;ii<np->nn;ii++) //对于之后的每个原子ii
            for(int jj=0;jj<np->ndp[ii].linkn;jj++) //对于ii原子的每个键jj
            {
                int iib=np->ndp[ii].links[jj].id; //获取成键对面的原子编号
                int eidii=np->ndp[ii].eid, eidjj=np->ndp[iib].eid; //获取两个原子的元素类型
                if(mkb[ii][jj]) continue;
                if(eidii==eida && eidjj==eidb) //如果是相同的成键
                {
                    t.push_back(fmtstr("%10.4f %10.4f",np->ndp[ii].pos.x, np->ndp[ii].pos.y));
                    t.push_back(fmtstr("%10.4f %10.4f",np->ndp[iib].pos.x, np->ndp[iib].pos.y));
                    t.push_back(fmtstr("%10s %10s","",""));
                    mkb[ii][jj]=1;
                    mkb[iib][AN_getInverseLink(np,ii,jj)]=1;
                }
                else if(eidii==eidb && eidjj==eida)
                {
                    t.push_back(fmtstr("%10.4f %10.4f",np->ndp[iib].pos.x, np->ndp[iib].pos.y));
                    t.push_back(fmtstr("%10.4f %10.4f",np->ndp[ii].pos.x, np->ndp[ii].pos.y));
                    t.push_back(fmtstr("%10s %10s","",""));
                    mkb[ii][jj]=1;
                    mkb[iib][AN_getInverseLink(np,ii,jj)]=1;
                }
            }
            maxln=my_max((int)t.size(), maxln);
            xydat.push_back(t);
        }
        
        for(int j=0, m=maxln; j<m; j++)
        {
            for(int i=0, n=xydat.size(); i<n; i++)
                if(j<(int)xydat[i].size())
                    fprintf(fp,"%s ",xydat[i][j].c_str());
                else
                    fprintf(fp,"%10s %10s","","");
            fprintf(fp,"\n");
        }
        fclose(fp);
        return AN_CMD_NORMAL;
    }
    
    return AN_CMD_UNKNOWN;//cmdend
}

string fmtstr(const char *fmt,...)
{
    char buf[1024];
    va_list vlist;
    va_start(vlist,fmt);
    vsnprintf(buf,1023,fmt,vlist);
    va_end(vlist);
    return string(buf);
}
