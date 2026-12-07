#pragma once
#include <string>
#include "../AtomNet/AtomNet.h"
int RunGUI(AN_NET *net,const std::string &config,const std::string &report,unsigned seed,const std::string &smoke);
int rg2GuiCommand(AN_NET *net,const char *command,bool dialogErrors=true);
void rg2GuiInitialize();
void rg2GuiShutdown();
void rg2GuiClose();
int rg2GuiMenu(unsigned id);

void rg2GuiRgs();
