@echo off
setlocal
if "%~1"=="" goto usage
set "HERE=%~dp0"
set "PYTHONUTF8=1"
set "VPY=%HERE%.flash_venv\Scripts\python.exe"
if exist "%VPY%" goto havevenv
echo Creating a private Python environment (first run only)...
py -3 -m venv "%HERE%.flash_venv" 2>nul
if exist "%VPY%" goto havevenv
python -m venv "%HERE%.flash_venv" 2>nul
if not exist "%VPY%" goto nopy

:havevenv
"%VPY%" -c "import PIL, serial" >nul 2>nul
if not errorlevel 1 goto ready
echo Installing Pillow and pyserial...
"%VPY%" -m pip install --disable-pip-version-check "pillow>=9.1" pyserial
if errorlevel 1 goto nopip

:ready
"%VPY%" "%HERE%send_image.py" "%~1" %2 %3 %4 %5 %6 %7 %8 %9
if errorlevel 1 goto end
timeout /t 5
exit /b 0

:usage
echo Drag a PNG or JPG file onto send_image.bat
echo or run:  send_image.bat picture.png --full --fit cover --port COM3
goto end
:nopy
echo ERROR: Python 3 not found. Install it from https://www.python.org
goto end
:nopip
echo ERROR: could not install packages. Check the internet connection.
:end
pause
exit /b 1
