@echo off
setlocal DisableDelayedExpansion
rem Launch the current project and its compiled Development Editor game module.
set "STYX_EDITOR=B:\Unreal Engine\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%STYX_EDITOR%" (
    echo Unreal Engine 5.8 was not found at the configured location.
    pause
    exit /b 1
)
if not exist "%~dp0Binaries\Win64\UnrealEditor-ProjectRogue.dll" (
    echo Build ProjectRogueEditor before launching the working project.
    pause
    exit /b 1
)
start "Chronicles of Styx - Working Build" "%STYX_EDITOR%" "%~dp0ProjectRogue.uproject" -game -nosplash
