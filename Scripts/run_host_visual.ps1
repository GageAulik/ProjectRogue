param([string]$Label='HostVisual01',[string]$Executable='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe',[switch]$Packaged)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a unique simple label.'}
if(!(Test-Path -LiteralPath $Executable)){throw 'Requested executable does not exist.'}
if(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'}){throw 'Another ProjectRogue game/editor is running.'}
$validation=$project+'/Saved/Validation/Host'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@()
if(!$Packaged){$arguments+=('"'+$project+'/ProjectRogue.uproject"')}
$arguments+=@('-game','-RogueHostVisualAudit',('-RogueHostLabel='+$Label),'-RogueNativeAutomation','-RogueRunSeed=170218','-unattended','-nosound','-windowed','-ForceRes','-ResX=1920','-ResY=1080',('-UserDir='+$userDir),('-abslog='+$log))
$process=Start-Process -FilePath $Executable -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;UserDir=$userDir;Log=$log;Executable=$Executable;Packaged=[bool]$Packaged;Report=$userDir+'/Saved/Validation/HostVisual/'+$Label+'/Report.json'}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
