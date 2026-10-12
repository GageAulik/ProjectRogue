@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Scripts\open_lobby_editor.ps1"
if errorlevel 1 pause
