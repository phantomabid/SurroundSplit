@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0SurroundSplit.ps1" -Action Uninstall
pause
