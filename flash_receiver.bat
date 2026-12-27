@echo off
setlocal
cd /d "%~dp0"
set "FW=eink_receiver_c6.bin"
set "SHA=5ef53b77e7055ea0e6539ce652428c7607fddd739d31254b9d8d7aa7d765d0e6"
set "VPY=%~dp0..\.flash_venv\Scripts\python.exe"
if not exist "%VPY%" set "VPY=%~dp0.flash_venv\Scripts\python.exe"
set "PORTARG=-p COM3"
if not "%~1"=="" set "PORTARG=-p %~1"

echo === nanoESP32-C6 e-ink image receiver flasher ===
if not exist "%FW%" goto nofw
certutil -hashfile "%FW%" SHA256 | findstr /i "%SHA%" >nul
if errorlevel 1 goto badfw

if exist "%VPY%" goto havevenv
echo Creating a private Python environment (first run only)...
py -3 -m venv "%~dp0.flash_venv" 2>nul
if exist "%VPY%" goto havevenv
python -m venv "%~dp0.flash_venv" 2>nul
if not exist "%VPY%" goto nopy

:havevenv
"%VPY%" -c "import esptool" >nul 2>nul
if not errorlevel 1 goto ready
echo Installing esptool...
"%VPY%" -m pip install --disable-pip-version-check "esptool>=4.8,<6"
if errorlevel 1 goto nopip

:ready
echo.
echo WARNING: this replaces the program on the nanoESP32-C6.
echo Port: %PORTARG%
echo Either USB-C port works. Close any serial monitor.
echo Press any key to flash, or close this window to cancel.
pause >nul
"%VPY%" -m esptool --chip esp32c6 %PORTARG% -b 460800 write_flash 0x0 "%FW%"
if errorlevel 1 goto failed
echo.
echo DONE. Now drag a PNG onto send_image.bat. The screen keeps its old picture until then.
pause
exit /b 0

:nofw
echo ERROR: %FW% not found next to flash_receiver.bat
goto end
:badfw
echo ERROR: firmware checksum mismatch. The file is damaged.
goto end
:nopy
echo ERROR: Python 3 not found. Install it from https://www.python.org
goto end
:nopip
echo ERROR: could not install esptool. Check the internet connection.
goto end
:failed
echo.
echo FLASH FAILED. Hold BOOT, tap RESET, release BOOT, then retry.
echo To choose a port, run:  flash_receiver.bat COM5
:end
pause
exit /b 1
