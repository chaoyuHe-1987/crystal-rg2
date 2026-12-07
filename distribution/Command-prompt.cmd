@echo off
setlocal
pushd "%~dp0" || exit /b 1
rg2.exe -t -p para.ini
set "rc=%errorlevel%"
popd
exit /b %rc%
