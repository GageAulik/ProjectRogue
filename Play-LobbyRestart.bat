@echo off
setlocal DisableDelayedExpansion
rem Optional argument: preview RunId, archive directory name, or full local archive path.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Scripts\launch_lobby_restart_preview.ps1" -Archive "%~1"
if errorlevel 1 pause
