@echo off
rem Double-click this to take back the last install of Cookie's Jar. Close the game first.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0undo.ps1" %*
