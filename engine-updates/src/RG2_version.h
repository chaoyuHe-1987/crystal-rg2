#ifndef _RG2_VERSION_H_
#define _RG2_VERSION_H_
#define RG2_VERSION "2.1.0-rc3"
extern const char str_app_name[]; //程序名称，具体实现在主程序代码中
extern const char str_app_ver[]; //版本编号，具体实现在主程序代码中
extern const char str_compile_date[]; //编译日期，具体实现在主程序代码中
extern const char str_compile_time[]; //编译时间，具体实现在主程序代码中
#define RG2_VERINFO "Program: %s; Version: %s; Source release: %s; Toolchain: %s.\n";
#define RG2_STATEMENT "\
=========================Welcome to RG2!=========================\n\
A crystal structure searching program based on Random searching \n\
strategy combining Group and Graph theory! \n\
The RG2 Code is protected by the Copyright Protection Center of \n\
China with the registration No. 2020SR0295721.\n\
You may contact us through hechaoyu@xtu.edu.cn if you find bugs or\n\
have any suggestions.\n\
Authors: ChaoYu He (hechaoyu@xtu.edu.cn), \n\
         XiZhi Shi (sxz139375@qq.com). \n\
                               2020-2022, at XiangTan University.\n\
==================================================================\n"
extern const char str_statement[]; //程序声明
extern const char str_verinfofmt[]; //版本信息格式
#endif // _RG2_VERSION_H_

