@echo off
rem Double-click this to add the mods of Cookie's Jar to HellForge. Close the game first. Same as install.cmd.
if exist "%~dp0install.ps1" goto run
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
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*
set "result=%errorlevel%"
if %result% geq 3 pause
exit /b %result%
