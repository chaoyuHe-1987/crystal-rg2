@echo off
setlocal EnableExtensions DisableDelayedExpansion
chcp 65001 >nul
pushd "%~dp0" || exit /b 1
set "caseid=%~1"
if not defined caseid set "caseid=replay"
if /i "%caseid%"=="--list" goto list
set "matched="
for /d %%G in (examples\*) do if /i "%%~nxG"=="%caseid%" set "matched=%%~nxG"
if not defined matched goto bad
if not exist runs\ mkdir runs || exit /b 1
:new
set "work=runs\%matched%-%RANDOM%-%RANDOM%"
if exist "%work%\" goto new
mkdir "%work%" 2>nul || exit /b 1
xcopy /e /i /q /y "examples\%matched%" "%work%" >nul || exit /b 1
echo Run directory "%CD%\%work%"
pushd "%work%" || exit /b 1
"..\..\rg2.exe" -p para.ini --plan
if errorlevel 1 goto done
"..\..\rg2.exe" -p para.ini --report run.json
:done
set "rc=%errorlevel%"
popd
popd
exit /b %rc%
:bad
echo Unknown example.
type examples\INDEX.txt
popd
exit /b 2
:list
type examples\INDEX.txt
popd
exit /b 0
