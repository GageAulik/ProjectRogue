param([string]$Label='Review01')
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique review label.'}
if(!(Test-Path -LiteralPath $editor)){throw 'Build the project editor before capturing quest boards.'}
if(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'}){throw 'Another ProjectRogue editor or game is running.'}
$validation=$project+'/Saved/Validation/QuestBoardRuns'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/QuestBoards-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@(
    ('"'+$project+'/ProjectRogue.uproject"'),'-game','-RogueQuestBoardAudit',('-RogueQuestBoardLabel='+$Label),
    '-unattended','-nosound','-nosplash','-RenderOffscreen','-windowed','-ForceRes','-ResX=1920','-ResY=1080',
    ('-UserDir='+$userDir),('-abslog='+$log)
)
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;UserDir=$userDir;Log=$log;Executable=$editor}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
