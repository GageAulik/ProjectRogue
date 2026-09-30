param([string]$Label='Ascension01',[string]$Power='',[ValidateRange(0,2)][int]$Branch=0,[switch]$UIOnly)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique review label.'}
if($Power -and $Power -notmatch '^[A-Za-z][A-Za-z0-9]+(,[A-Za-z][A-Za-z0-9]+)*$'){throw 'Use stable parent power IDs separated by commas.'}
if(!(Test-Path -LiteralPath $editor)){throw 'Build the editor before capturing Evolutions.'}
if(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'}){throw 'Another ProjectRogue editor or game is running.'}
$validation=$project+'/Saved/Validation/AscensionRuns'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/Ascension-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@(
    ('"'+$project+'/ProjectRogue.uproject"'),'-game','-RogueAscensionAudit',('-RogueAscensionLabel='+$Label),
    '-RogueRunSeed=131071','-unattended','-nosound','-nosplash','-RenderOffscreen','-windowed','-ForceRes','-ResX=1920','-ResY=1080',
    ('-UserDir='+$userDir),('-abslog='+$log)
)
if($Power){$arguments+=('-RogueAscensionOnly='+$Power)}
if($Branch){$arguments+=('-RogueAscensionBranch='+$Branch)}
if($UIOnly){$arguments+='-RogueAscensionUIOnly'}
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;Power=$Power;Branch=$Branch;UIOnly=[bool]$UIOnly;UserDir=$userDir;Log=$log;Executable=$editor;CaptureFPS=12;SimulationHz=60;Report=$userDir+'/Saved/Validation/Ascension/'+$Label+'/Report.json'}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
