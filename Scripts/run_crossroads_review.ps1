param([string]$Label='Rendered01',[string]$Executable='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe',[switch]$Shipping)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
$root=$project+'/Saved/Validation/Crossroads'
if([IO.Path]::GetFileName($Label) -ne $Label -or [string]::IsNullOrWhiteSpace($Label)){throw 'Use a simple unique review label.'}
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,ProjectRogue,ProjectRogue-Win64-Shipping -ErrorAction SilentlyContinue){throw 'Another game/editor is running.'}
$userDir=$root+'/'+$Label+'User'
if(Test-Path -LiteralPath $userDir){throw 'Choose a new label to retain prior review results.'}
New-Item -ItemType Directory -Force -Path $root | Out-Null
$arguments=@('-unattended','-windowed','-ForceRes','-ResX=1600','-ResY=900','-RogueRunSeed=699783456','-RogueCrossroadsAudit',('-RogueCrossroadsLabel='+$Label),('-UserDir='+$userDir),('-abslog='+$project+'/Saved/Logs/Crossroads-'+$Label+'.log'))
if(!$Shipping){$arguments=@(('"'+$project+'/ProjectRogue.uproject"'),'-game')+$arguments}
$process=Start-Process -FilePath $Executable -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;UserDir=$userDir;ReportDirectory=($userDir+'/Saved/Validation/Crossroads/'+$Label);Label=$Label}
$record|ConvertTo-Json|Set-Content -LiteralPath ($root+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
