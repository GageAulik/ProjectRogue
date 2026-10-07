param([string]$Label='Ascension01',[string]$Power='',[ValidateRange(0,2)][int]$Branch=0,[switch]$UIOnly,[switch]$Boss,[switch]$Invested,[switch]$Reduced,[switch]$Catalog,[switch]$Compact,[switch]$RoadStress,[switch]$AllowConcurrentAudits,[ValidateSet(4,12)][int]$CaptureFPS=4)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique review label.'}
if($Power -and $Power -notmatch '^[A-Za-z][A-Za-z0-9]+(,[A-Za-z][A-Za-z0-9]+)*$'){throw 'Use stable parent power IDs separated by commas.'}
if(!(Test-Path -LiteralPath $editor)){throw 'Build the editor before capturing Evolutions.'}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
if(Get-CimInstance Win32_Process | Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue' -and
      !($AllowConcurrentAudits -and $_.CommandLine -match '\-RogueAscensionAudit' -and $_.CommandLine -match '\-UserDir=B:/Rogue/ProjectRogue/Saved/Validation/AscensionRuns/')) -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
}){throw 'Another ProjectRogue editor or working build is running.'}
$validation=$project+'/Saved/Validation/AscensionRuns'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/Ascension-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@(
    ('"'+$project+'/ProjectRogue.uproject"'),'-game','-RogueAscensionAudit',('-RogueAscensionLabel='+$Label),
    ('-RogueAscensionCaptureFPS='+$CaptureFPS),'-RogueRunSeed=131071','-unattended','-nosound','-nosplash','-RenderOffscreen','-windowed','-ForceRes','-ResX=1920','-ResY=1080',
    ('-UserDir='+$userDir),('-abslog='+$log)
)
if($Power){$arguments+=('-RogueAscensionOnly='+$Power)}
if($Branch){$arguments+=('-RogueAscensionBranch='+$Branch)}
if($Boss){$arguments+='-RogueAscensionBoss'}
if($Invested){$arguments+='-RogueAscensionInvested'}
if($Reduced){$arguments+='-RogueAscensionReduced'}
if($UIOnly){$arguments+='-RogueAscensionUIOnly'}
if($Catalog){$arguments+='-RogueAscensionCatalog'}
if($Compact){$arguments+='-RogueAscensionCompact'}
if($RoadStress){$arguments+='-RogueAscensionRoadStress'}
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;Power=$Power;Branch=$Branch;UIOnly=[bool]$UIOnly;Boss=[bool]$Boss;Invested=[bool]$Invested;Reduced=[bool]$Reduced;Catalog=[bool]$Catalog;Compact=[bool]$Compact;RoadStress=[bool]$RoadStress;UserDir=$userDir;Log=$log;Executable=$editor;CaptureFPS=$CaptureFPS;SimulationHz=60;Report=$userDir+'/Saved/Validation/Ascension/'+$Label+'/Report.json'}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
