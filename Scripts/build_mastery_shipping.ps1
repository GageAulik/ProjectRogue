$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'}){throw 'Another ProjectRogue game/editor is running.'}
& 'B:/Unreal Engine/UE_5.8/Engine/Build/BatchFiles/RunUAT.bat' BuildCookRun ('-project='+$project+'/ProjectRogue.uproject') -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -prereqs ('-stagingdirectory='+$project+'/Saved/FriendBuild/Stage-Mastery-20260915') ('-archivedirectory='+$project+'/Saved/FriendBuild/Archive-Mastery-20260915') -utf8output -unattended -nocompileeditor
if($LASTEXITCODE -ne 0){throw 'Shipping build failed.'}
