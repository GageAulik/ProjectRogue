@echo off
if exist "%~dp0Packaged\Windows\ProjectRogue.exe" (
    start "Project Rogue" "%~dp0Packaged\Windows\ProjectRogue.exe" -windowed -ResX=1600 -ResY=900
    exit /b
)
start "Project Rogue" "B:\Unreal Engine\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0ProjectRogue.uproject" /Game/Maps/ShoresOfStyx -game -windowed -ResX=1600 -ResY=900 -nosplash
