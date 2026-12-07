@echo off
setlocal
cd /d "%~dp0"
if exist ".venv\Scripts\python.exe" goto checkdeps
where py >nul 2>nul
if errorlevel 1 goto trypython
py -3 -c "import sys; sys.exit(0 if sys.version_info >= (3,11) else 1)" >nul 2>nul
if errorlevel 1 goto trypython
py -3 -m venv .venv
goto aftervenv
:trypython
python -c "import sys; sys.exit(0 if sys.version_info >= (3,11) else 1)" >nul 2>nul
if errorlevel 1 goto nopython
python -m venv .venv
:aftervenv
if not exist ".venv\Scripts\python.exe" goto failed
:checkdeps
".venv\Scripts\python.exe" -c "import numpy, ase, spglib; assert ase.__version__ == '3.30.0' and spglib.__version__ == '2.8.0'" >nul 2>nul
if not errorlevel 1 goto launch
echo First launch: installing required packages. Internet is needed once.
".venv\Scripts\python.exe" -m pip install -r requirements.txt
if errorlevel 1 goto failed
:launch
".venv\Scripts\python.exe" app.py
if errorlevel 1 goto failed
goto end
:nopython
echo Python 3.11 or later is required. Install Python and select Add Python to PATH.
echo Then double-click run.bat again.
echo Press any key to close this window.
pause >nul
goto end
:failed
echo Startup failed. The error is shown above.
echo Press any key to close this window.
pause >nul
:end
endlocal
