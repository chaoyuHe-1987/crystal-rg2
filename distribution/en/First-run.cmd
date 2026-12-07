@echo off
setlocal
call "%~dp0Run-example.cmd" replay
set "rc=%errorlevel%"
pause
exit /b %rc%
