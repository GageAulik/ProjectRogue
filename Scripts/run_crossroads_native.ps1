param([string]$Label='NativeFinal')
$ErrorActionPreference='Stop'
# Run only after the parent has completed the current editor build (Build04).
$project='B:/Rogue/ProjectRogue'
$validation=$project+'/Saved/Validation/Crossroads'
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$manifest=$project+'/Saved/Backups/Before-Crossroads-20260913/CopiedProfiles.json'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique native-test label.'}
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd,ProjectRogue,ProjectRogue-Win64-Shipping -ErrorAction SilentlyContinue){throw 'Another game/editor is running.'}
if(!(Test-Path -LiteralPath $editor) -or !(Test-Path -LiteralPath $manifest)){throw 'The editor and copied-profile manifest must exist.'}
$userDir=$validation+'/'+$Label+'User'
$reportDir=$validation+'/'+$Label
$copiedReport=$validation+'/'+$Label+'-CopiedProfiles.json'
$log=$project+'/Saved/Logs/Crossroads-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $reportDir) -or (Test-Path -LiteralPath $copiedReport) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@(
    ('"'+$project+'/ProjectRogue.uproject"'),
    '-unattended','-NullRHI','-nosound','-nosplash','-nop4',
    ('-UserDir='+$userDir),('-abslog='+$log),
    '-ExecCmds="Automation RunTests ProjectRogue"',
    '-TestExit="Automation Test Queue Empty"',
    ('-ReportExportPath='+$reportDir),
    ('-RogueCopiedProfileManifest='+$manifest),
    ('-RogueCopiedProfileReport='+$copiedReport)
)
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;UserDir=$userDir;ReportDirectory=$reportDir;CopiedProfileReport=$copiedReport;Log=$log}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
