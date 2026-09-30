param([string]$Label='SiegeRender01',[string]$Executable='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe',[switch]$Packaged,[int]$HostRank=0,[switch]$FullScanSeparation)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a unique simple label.'}
if(!(Test-Path -LiteralPath $Executable)){throw 'Requested executable does not exist.'}
$validation=$project+'/Saved/Validation/Siege'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/Siege-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@()
if(!$Packaged){$arguments+=('"'+$project+'/ProjectRogue.uproject"')}
$arguments+=@('-game','-RogueSiegeAudit',('-RogueSiegeLabel='+$Label),'-RogueNativeAutomation','-RogueRunSeed=170218','-unattended','-nosound','-windowed','-ForceRes','-ResX=1920','-ResY=1080',('-UserDir='+$userDir),('-abslog='+$log))
$arguments+=('-RogueHostRank='+$HostRank)
if($FullScanSeparation){$arguments+='-RogueSeparationFullScan'}
$process=Start-Process -FilePath $Executable -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;UserDir=$userDir;Log=$log;Executable=$Executable;Packaged=[bool]$Packaged;FullScanSeparation=[bool]$FullScanSeparation;Report=$userDir+'/Saved/Validation/Siege/'+$Label+'/Report.json'}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
