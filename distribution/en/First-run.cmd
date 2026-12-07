@echo off
setlocal
chcp 65001 >nul
call "%~dp0Run-example.cmd" replay
set "rc=%errorlevel%"
echo The installation check has finished. Open rg2.exe for the viewer and command line, or Command-prompt.cmd for the command line alone.
echo Press any key to close this window.
pause >nul
exit /b %rc%
