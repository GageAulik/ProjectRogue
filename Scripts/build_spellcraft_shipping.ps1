param([string]$Label='Spellcraft-20260915')
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique build label.'}
if(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'}){throw 'Another ProjectRogue game/editor is running.'}
$stage=$project+'/Saved/FriendBuild/Stage-'+$Label
$archive=$project+'/Saved/FriendBuild/Archive-'+$Label
if((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $archive)){throw 'Choose a fresh label to preserve previous builds.'}
& 'B:/Unreal Engine/UE_5.8/Engine/Build/BatchFiles/RunUAT.bat' BuildCookRun ('-project='+$project+'/ProjectRogue.uproject') -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -prereqs ('-stagingdirectory='+$stage) ('-archivedirectory='+$archive) -utf8output -unattended -nocompileeditor
if($LASTEXITCODE -ne 0){throw 'Shipping build failed.'}
