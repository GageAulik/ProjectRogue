param([Parameter(Mandatory=$true)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$root=Join-Path $project ('Saved/Validation/UIOverhaul-20261013/'+$Label)
if(Test-Path -LiteralPath $root){throw 'Choose a new label to preserve previous results.'}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
if(Get-CimInstance Win32_Process|Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
}){throw 'Another ProjectRogue editor or working build is running.'}
New-Item -ItemType Directory -Path $root|Out-Null
$groups='ProjectRogue.UI+ProjectRogue.Settings+ProjectRogue.Audio+ProjectRogue.Dealer+ProjectRogue.Progression.FilteredSalvageAtomicityAndSharedProtections+ProjectRogue.Progression.SharedGearAcrossCharactersAndForge+ProjectRogue.Progression.VersionNineSharedInventoryMigration+ProjectRogue.Animation.ApprovedCharacter+ProjectRogue.LaunchMenu.SavedConsentAndMonotonicClock+ProjectRogue.LaunchMenu.AutomationRouting+ProjectRogue.LaunchMenu.LifecycleAndConsentGate'
$arguments=@(('"'+(Join-Path $project 'ProjectRogue.uproject')+'"'),'-unattended','-nosound','-nosplash','-nop4','-nullrhi',
    ('"-UserDir='+(Join-Path $root 'User')+'"'),('"-abslog='+(Join-Path $root 'Run.log')+'"'),
    ('"-ExecCmds=Automation RunTests '+$groups+'"'),'"-TestExit=Automation Test Queue Empty"',('"-ReportExportPath='+(Join-Path $root 'Report')+'"'))
$process=Start-Process -FilePath 'B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' -ArgumentList $arguments -WindowStyle Hidden -PassThru
$record=[pscustomobject]@{pid=$process.Id;started_utc=$process.StartTime.ToUniversalTime().ToString('o');root=$root;report=(Join-Path $root 'Report/index.json');log=(Join-Path $root 'Run.log');groups=$groups;arguments=$arguments}
$record|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $root 'Process.json')
$record|ConvertTo-Json -Depth 4
