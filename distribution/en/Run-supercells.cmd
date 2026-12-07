@echo off
setlocal
cd /d "%~dp0"
set n=1
:choose
if not exist "graphene-run-%n%" goto run
set /a n+=1
goto choose
:run
rg2.exe --no-gui -c "load examples/graphyne/graphene.vasp; fscell -unique -2d 3 -cmin 2 -cmax 30 -o graphene-run-%n%"
set "rc=%errorlevel%"
if /i not "%~1"=="--no-pause" (
    echo Press any key to close this window.
    pause >nul
)
exit /b %rc%
