param([Parameter(Mandatory=$true)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$root=Join-Path $project ('Saved/Validation/ApprovedCharacters/'+$Label)
if(Test-Path -LiteralPath $root){throw 'Choose a new label to preserve previous results.'}
if(@(Get-Process -ErrorAction Stop|Where-Object {$_.ProcessName -match '^(UnrealEditor.*|ProjectRogue.*)$'}).Count){throw 'Another editor or game is running.'}
New-Item -ItemType Directory -Path $root|Out-Null
$groups='ProjectRogue.Animation+ProjectRogue.Combat.AnimationStatesAndAttackRelease+ProjectRogue.Combat.WeaponsEnemyWarningsAndTalents+ProjectRogue.Combat.CasterBlinkHexAndRelicEffects+ProjectRogue.Progression.CharacterFamiliesAndIsolation'
$arguments=@(('"'+(Join-Path $project 'ProjectRogue.uproject')+'"'),'-unattended','-nosound','-nosplash','-nop4','-nullrhi',
    ('"-UserDir='+(Join-Path $root 'User')+'"'),('"-abslog='+(Join-Path $root 'Run.log')+'"'),
    ('"-ExecCmds=Automation RunTests '+$groups+'"'),'"-TestExit=Automation Test Queue Empty"',('"-ReportExportPath='+(Join-Path $root 'Report')+'"'))
$process=Start-Process -FilePath 'B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' -ArgumentList $arguments -WindowStyle Hidden -PassThru
$record=[pscustomobject]@{pid=$process.Id;root=$root;report=(Join-Path $root 'Report/index.json');log=(Join-Path $root 'Run.log');groups=$groups;arguments=$arguments}
$record|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $root 'Process.json')
$record|ConvertTo-Json -Depth 4
