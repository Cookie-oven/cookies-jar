@echo off
rem Double-click this to make a small, cleaned log zip on your Desktop.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0collect-logs.ps1" %*
