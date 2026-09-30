param([string]$Label='PowerMotion01',[string]$Power='')
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique review label.'}
$powers=@('TidalWave','PestilentBloom','SearingBrand','StaticField','EternalWinter','FrozenSpikes','EmberFan','Riptide','DivineReprisal','WildHunt','IonSparks','Deluge','StolenTime','Retaliation','SacredGround','BloodNova','OlympianTempest','MoonScythe')
if($Power -and $Power -notin $powers){throw 'Choose a power covered by the motion review.'}
if(!(Test-Path -LiteralPath $editor)){throw 'Build the editor before capturing power motion.'}
if(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'}){throw 'Another ProjectRogue editor or game is running.'}
$validation=$project+'/Saved/Validation/PowerMotionRuns'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/PowerMotion-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@(
    ('"'+$project+'/ProjectRogue.uproject"'),'-game','-RoguePowerMotionAudit',('-RoguePowerMotionLabel='+$Label),
    '-RogueRunSeed=131071','-unattended','-nosound','-nosplash','-RenderOffscreen','-windowed','-ForceRes','-ResX=1920','-ResY=1080',
    ('-UserDir='+$userDir),('-abslog='+$log)
)
if($Power){$arguments+=('-RoguePowerMotionOnly='+$Power)}
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;Power=$Power;UserDir=$userDir;Log=$log;Executable=$editor;CaptureFPS=15;SimulationHz=60;Report=$userDir+'/Saved/Validation/PowerMotion/'+$Label+'/Report.json'}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
