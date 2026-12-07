@echo off
setlocal
chcp 65001 >nul
call "%~dp0Run-example.cmd" replay
set "rc=%errorlevel%"
echo 自检已结束。双击 rg2.exe 可同时打开结构窗口与命令行，或双击 Command-prompt.cmd 仅输入命令。
pause
exit /b %rc%
