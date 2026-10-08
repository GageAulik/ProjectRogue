param(
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='Native01',
    [string]$EngineRoot='B:/Unreal Engine/UE_5.8'
)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$root=Join-Path $project ('Saved/Validation/Lobby-20261008/'+$Label)
if(Test-Path -LiteralPath $root){throw 'Use a fresh label to retain previous validation evidence.'}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
if(Get-CimInstance Win32_Process|Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
}){throw 'Another ProjectRogue editor or working build is running.'}
New-Item -ItemType Directory -Path $root|Out-Null
$protected=@()
foreach($saved in @((Join-Path $project 'Saved'),(Join-Path $project 'Packaged/Windows/ProjectRogue/Saved'))){
    foreach($relative in @('SaveGames','Reports','PlaytestReports','Telemetry')){
        $directory=Join-Path $saved $relative
        if(Test-Path -LiteralPath $directory){$protected+=@(Get-ChildItem -LiteralPath $directory -File -Recurse)}
    }
    foreach($relative in @('Config/Windows/GameUserSettings.ini','Config/WindowsEditor/GameUserSettings.ini','Config/Windows/Game.ini','Config/WindowsEditor/Game.ini')){
        $path=Join-Path $saved $relative
        if(Test-Path -LiteralPath $path){$protected+=Get-Item -LiteralPath $path}
    }
}
$hashes=@($protected|Sort-Object FullName -Unique|ForEach-Object {[pscustomobject]@{path=$_.FullName;bytes=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}})
ConvertTo-Json -InputObject $hashes -Depth 4|Set-Content -LiteralPath (Join-Path $root 'ProtectedBefore.json')
$groups='ProjectRogue.Lobby+ProjectRogue.LaunchMenu+ProjectRogue.World.SanctuaryInteractionsAndRunTransitions+ProjectRogue.World.StableNearbyInteractionPrompts+ProjectRogue.Refinement.SanctuaryFloorLayerAndSceneryLifetime+ProjectRogue.Divinity.MoonScytheFlightPiercingTerrainAndSpin'
$user=Join-Path $root 'User'
$report=Join-Path $root 'Report'
$log=Join-Path $root 'Run.log'
$arguments=@(('"'+(Join-Path $project 'ProjectRogue.uproject')+'"'),'-unattended','-nosound','-nosplash','-nop4','-nullrhi',
    ('"-UserDir='+$user+'"'),('"-abslog='+$log+'"'),
    ('"-ExecCmds=Automation RunTests '+$groups+'"'),
    '"-TestExit=Automation Test Queue Empty"',('"-ReportExportPath='+$report+'"'))
$process=Start-Process -FilePath (Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe') -ArgumentList $arguments -WindowStyle Hidden -PassThru
$record=[pscustomobject]@{pid=$process.Id;started_utc=$process.StartTime.ToUniversalTime().ToString('o');root=$root;report=$report;log=$log;groups=$groups;arguments=$arguments}
$record|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $root 'Process.json')
$record|ConvertTo-Json -Depth 5
