param(
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='Native01',
    [string]$EvidenceRoot='Saved/Validation/Lobby-20261008',
    [string]$EngineRoot='B:/Unreal Engine/UE_5.8'
)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$validation=[IO.Path]::GetFullPath((Join-Path $project 'Saved/Validation'))
$evidence=if([IO.Path]::IsPathRooted($EvidenceRoot)){[IO.Path]::GetFullPath($EvidenceRoot)}else{[IO.Path]::GetFullPath((Join-Path $project $EvidenceRoot))}
if(!$evidence.StartsWith($validation+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'EvidenceRoot must be below this checkout Saved/Validation.'}
$root=Join-Path $evidence $Label
if(Test-Path -LiteralPath $root){throw 'Use a fresh label to retain previous validation evidence.'}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
try{
    $activeProjectProcesses=@(Get-CimInstance Win32_Process -ErrorAction Stop|Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
    })
}
catch{
    Write-Warning 'Process command lines are unavailable; using a conservative UnrealEditor/ProjectRogue process-name guard.'
    $activeProjectProcesses=@(Get-Process -ErrorAction Stop|Where-Object {$_.ProcessName -match '^(UnrealEditor.*|ProjectRogue.*)$'})
}
if($activeProjectProcesses.Count){throw 'Another ProjectRogue editor or working build is running.'}
New-Item -ItemType Directory -Path $root|Out-Null
# Capture the current checkout rather than attaching historical test provenance.
# Git is rooted at ProjectRogue; its parent workspace is not the repository.
$inputOutput=(& git -C $project -c ('safe.directory='+$project.Replace('\','/')) ls-files -z --cached --others --exclude-standard)
if($LASTEXITCODE -ne 0){throw 'Cannot identify the current native-review source inputs.'}
$inputNames=@($inputOutput.Split([char]0)|Where-Object{$_})
$sourceInputs=@($inputNames|Sort-Object -Unique|ForEach-Object {
    $inputPath=[IO.Path]::GetFullPath((Join-Path $project $_))
    if(!$inputPath.StartsWith($project+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'A native-review input escapes the project.'}
    $exists=Test-Path -LiteralPath $inputPath -PathType Leaf
    [pscustomobject]@{path=$_.Replace('\','/');exists=$exists;bytes=$(if($exists){(Get-Item -LiteralPath $inputPath).Length}else{$null});sha256=$(if($exists){(Get-FileHash -LiteralPath $inputPath -Algorithm SHA256).Hash.ToLowerInvariant()}else{$null})}
})
$sourceInventoryPath=Join-Path $root 'InputsBefore.json'
ConvertTo-Json -InputObject $sourceInputs -Depth 5|Set-Content -LiteralPath $sourceInventoryPath
$sourceCommit=(& git -C $project -c ('safe.directory='+$project.Replace('\','/')) rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0){throw 'Cannot identify the native-review checkout commit.'}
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
$record=[pscustomobject]@{pid=$process.Id;started_utc=$process.StartTime.ToUniversalTime().ToString('o');root=$root;report=$report;log=$log;groups=$groups;arguments=$arguments;source_commit=$sourceCommit;source_input_count=$sourceInputs.Count;source_inventory_before=$sourceInventoryPath;source_inventory_before_sha256=(Get-FileHash -LiteralPath $sourceInventoryPath -Algorithm SHA256).Hash.ToLowerInvariant();test_scope='Current selected automation groups; genuine result counts and logged process exit must be collected after completion'}
$modulePath=Join-Path $project 'Binaries/Win64/UnrealEditor-ProjectRogue.dll'
if(Test-Path -LiteralPath $modulePath -PathType Leaf){$record|Add-Member -NotePropertyName module_identity -NotePropertyValue ([pscustomobject]@{path=$modulePath;sha256=(Get-FileHash -LiteralPath $modulePath -Algorithm SHA256).Hash.ToLowerInvariant();modified_utc=(Get-Item -LiteralPath $modulePath).LastWriteTimeUtc.ToString('o')})}
$record|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $root 'Process.json')
$record|ConvertTo-Json -Depth 5
