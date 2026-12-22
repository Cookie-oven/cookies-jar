@echo off
rem Double-click this to see whether your HellForge fits Cookie's Jar. It changes nothing.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -CheckOnly %*
