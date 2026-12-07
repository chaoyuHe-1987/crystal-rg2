#include "../frontend/Workflow.h"
#include <windows.h>
#include <GL/gl.h>
#include "../WinGL/mglWin.h"
#include "../AtomNet/AtomNet.h"
#include "DrawStruct.h"
#include <vector>
using std::vector;

vector<AN_NET *> traj_p; //原子轨迹结构数组
int traj_fn=0, traj_fi=0; //原子轨迹的总帧数和当前帧索引
int traj_isLoop=0, traj_isPlay=0; //是否循环播放
double traj_lt=-1; //上一帧时间
int traj_line=0, traj_point=0; //是否显示轨迹线

inline int hasBond(const AN_NET *np)
{
    for(int i=0;i<np->sn;i++)
        if(np->ndp[np->snp[i].opl[0]].linkn>0)
            return 1;
    return 0;
}
      
int do_drawTrajCmd(const char * cmd)
{
    char buf[AN_CMD_MAXLEN]; int rn,spos=0;
    //以下三个宏用于方便从命令字符串cmd中读取参数
    //判断命令字符串中的下一个单词是否是指定值：
    #define isNext(str) ( (sscanf(cmd+spos," %s%n", buf, &rn)==1) && (strcmp(buf,(str))==0) && (spos+=rn) )
    //获取之后的n个参数，fmt是格式字符串，指定参数类型，其开头必须有空格，且结尾不能有空格：
    #define getArg(n,fmt,...) ( (sscanf(cmd+spos, fmt"%n ", ##__VA_ARGS__, &rn)==n) && (spos+=rn) )
    //判断是否到达命令字符串末尾：
    #define isLast() ( sscanf(cmd+spos," %s%n", buf, &rn)!=1 )
    if(isRuning && rg2::firstWord(cmd)!="help")
        return 0;
    if(isNext("load"))
    {
        char filename[1024];
        traj_isPlay=0;
        if(!getArg(1," %s",filename))
        {
            printf("No arc file name specified!\n");
            return 0;
        }
        if(isExtName(filename,"arc"))
        {
            int pn=AN_arcLoad(0,0,filename);
            if(pn>0)
            {
                for(int i=traj_p.size();i<pn;i++)
                    traj_p.push_back(AN_new(1,1,SPACEGROUP));
                traj_fn=AN_arcLoad(pn,&traj_p[0],filename);
            }
        }
        else if(isExtName(filename,"cif"))
        {
            extern int AN_pos2net(PosFile *, AN_NET *);
            PosFile *datp;
            FILE * fp=fopen(filename,"rb");
            if(fp==0)
                dbgerrret(0,"Can't open cif file %s !\n",filename);
            int pn=0;
            while((datp=posdat_freadcif(fp)))
            {
                if(pn>=(int)traj_p.size())
                    traj_p.push_back(AN_new(1,1,SPACEGROUP));
                AN_pos2net(datp,traj_p[pn]);
                sprintf(traj_p[pn]->fname,"%s_frame%d",filename,pn+1);//设置源文件名
                posdat_free(datp);
                pn++;
            }
            fclose(fp);
            if(pn>0)
                traj_fn=pn;
        }
        else
        {
            printf("File format not supported! File: %s.\n",filename);
        }
        for(int i=0;i<traj_fn;i++)
        {
            if(!hasBond(traj_p[i]))
            {
                AN_updatNodeAll(traj_p[i]);
                AN_calcnet(traj_p[i],-1,0);
            }
        }
        if(traj_fn>1)
        {
            printf("Frame %d, atom %d\n",traj_fn, traj_p.front()->nn);
            traj_lt=-1;
            traj_fi=0;
        }
        return traj_fn;
    }
    if(isNext("play"))
    {
        traj_isPlay=1;
        if(traj_fi>=traj_fn)
            traj_fi=0;
        return 0;
    }
    if(isNext("stop"))
    {
        traj_isPlay=0;
        return 0;
    }
    if(isNext("loop"))
    {
        traj_isLoop=traj_isPlay=!traj_isPlay;
        return 0;
    }
    if(isNext("line"))
    {
        if(!getArg(1," %d",&traj_line))
            traj_line=!traj_line;
        return 0;
    }
    if(isNext("point"))
    {
        if(!getArg(1," %d",&traj_point))
            traj_point=!traj_point;
        return 0;
    }
    printf("可用traj命令：\n"
            "\ttraj play: 播放轨迹动画\n"
            "\ttraj stop: 停止轨迹动画\n"
            "\ttraj loop: 循环播放轨迹动画\n"
            "\ttraj line: 显示/清除轨迹线\n"
            "\ttraj point: 显示/清除点云\n"
            "\ttraj load: 载入轨迹文件，目前支持arc格式和cif格式\n");
    return 0;
}

void do_drawTrajAnim(AN_NET* np)
{
    if(traj_fn>1)
    {
        glColor3f(1,1,1);
        mglPrint2dv("Frame %d/%d\n",traj_fi,traj_fn);
    }
    if(isRuning)
        traj_isPlay=0;
    if(!traj_isPlay || traj_fn<=0)
        return;
    double nt=getTimeSec(), dt=0.02;//dura/traj_fn;
    if(traj_lt<=0 || nt-traj_lt>dt)
    {
        traj_lt=nt;
        traj_fi++;
        if(traj_fi>=traj_fn)
        {
            if(traj_isLoop)
                traj_fi=0;
            else
            {
                traj_isPlay=0;
                return;
            }
        }
        AN_copy(traj_p[traj_fi],np);
    }
}
void do_drawTrajLine(const AN_NET* np)
{
    if(traj_fn<=0 || traj_line==0)return;
    int anmax=0;
    for(int i=0;i<traj_fn;i++)
        anmax=my_max(anmax,traj_p[i]->nn);
    EnableLight(0); EnableTex(0);
    glColor3f(1,1,1); glLineWidth(1.5);
    for(int i=0;i<anmax;i++)
    {
        glBegin(GL_LINE_STRIP);
        for(int j=0;j<traj_fn;j++)
        {
            if(i>=traj_p[j]->nn)
                break;
            vec3f pos=traj_p[j]->mati*traj_p[j]->ndp[i].pos;
            if(j>0 && i<traj_p[j-1]->nn)
            {
                vec3f pos0=traj_p[j-1]->mati*traj_p[j-1]->ndp[i].pos;
                if((pos0-pos).len()>0.5)
                {
                    glEnd();
                    glBegin(GL_LINE_STRIP);
                }
            }
            pos=pos2gui(np->mat*pos);
            glVertex3fv(&pos.x);
        }
        glEnd();
    }
}
void do_drawTrajPoint(const AN_NET* np)
{
    if(traj_fn<=0 || traj_point==0)return;
    EnableLight(0); EnableTex(0);
    glColor3f(1,1,1); glPointSize(1.5);
    glBegin(GL_POINTS);
    for(int i=0;i<traj_fn;i++)
    {
        for(int j=0;j<traj_p[i]->nn;j++)
        {
            vec3f pos=traj_p[i]->mati*traj_p[i]->ndp[j].pos;
            pos=pos2gui(np->mat*pos);
            glVertex3fv(&pos.x);
        }
    }
    glEnd();
}
