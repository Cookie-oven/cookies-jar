@echo off
rem Double-click this to make a small, cleaned log zip on your Desktop.
if exist "%~dp0collect-logs.ps1" goto run
echo.
echo   STOPPED: the zip is not unpacked yet. Nothing was changed.
echo.
echo   1. Close this window and go back to the zip you downloaded.
echo   2. Right-click the zip and choose "Extract All...", then "Extract".
echo   3. Open the new folder and double-click this file again in there.
echo.
pause
exit /b 1
:run
rem Windows' own PowerShell by its full path, so nothing with that name in this folder can run instead
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0collect-logs.ps1" %*
set "result=%errorlevel%"
rem 0 = done, 2 = the script itself said why it stopped. Anything else: Windows did not let it run, so keep the window open
if "%result%"=="0" goto end
if "%result%"=="2" goto end
echo.
echo   Windows did not let the script run. Please send a picture of this window through the bug form:
echo   https://tally.so/r/bZkM5g
pause
:end
exit /b %result%
