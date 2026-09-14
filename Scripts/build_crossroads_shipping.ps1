$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,ProjectRogue,ProjectRogue-Win64-Shipping -ErrorAction SilentlyContinue){throw 'Another game/editor is running.'}
& 'B:/Unreal Engine/UE_5.8/Engine/Build/BatchFiles/RunUAT.bat' BuildCookRun ('-project='+$project+'/ProjectRogue.uproject') -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -prereqs ('-stagingdirectory='+$project+'/Saved/FriendBuild/Stage-Crossroads-20260913') ('-archivedirectory='+$project+'/Saved/FriendBuild/Archive-Crossroads-20260913') -utf8output -unattended -nocompileeditor
if($LASTEXITCODE -ne 0){throw 'Shipping build failed.'}
