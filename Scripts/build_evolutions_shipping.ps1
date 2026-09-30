param(
    [string]$PythonPath = 'C:/Users/Gage/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe',
    [string]$EngineRoot = 'B:/Unreal Engine/UE_5.8',
    [ValidatePattern('^[A-Za-z0-9][A-Za-z0-9._-]{0,79}$')]
    [string]$RunId = ('Evolutions-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss') + '-' + [Guid]::NewGuid().ToString('N').Substring(0,8))
)
$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$uat = Join-Path $EngineRoot 'Engine/Build/BatchFiles/RunUAT.bat'
$provenance = Join-Path $PSScriptRoot 'release_source_manifest.py'
if (!(Test-Path -LiteralPath $PythonPath -PathType Leaf)) { throw 'PythonPath does not exist.' }
if (!(Test-Path -LiteralPath $uat -PathType Leaf)) { throw 'EngineRoot does not contain RunUAT.bat.' }
$workingBinaries = (Join-Path $project 'Binaries') + [IO.Path]::DirectorySeparatorChar
# Previously packaged releases have separate binaries and may remain open.
if (Get-CimInstance Win32_Process | Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries, [StringComparison]::OrdinalIgnoreCase))
}) { throw 'The ProjectRogue editor or working build is running and may hold build inputs open.' }

$stage = Join-Path $project ('Saved/FriendBuild/Stage-' + $RunId)
$archive = Join-Path $project ('Saved/FriendBuild/Archive-' + $RunId)
$validation = Join-Path $project ('Saved/Validation/Shipping-' + $RunId)
foreach ($path in @($stage, $archive, $validation)) {
    if (Test-Path -LiteralPath $path) { throw "Build destination already exists: $path. Choose a new RunId." }
}
foreach ($path in @($stage, $archive, $validation)) {
    New-Item -ItemType Directory -Path $path | Out-Null
}
$manifest = Join-Path $validation 'source-inputs.json'
& $PythonPath $provenance capture --project $project --manifest $manifest --run-id $RunId --archive $archive --stage $stage --engine-root $EngineRoot
if ($LASTEXITCODE -ne 0) { throw 'Before-build source verification failed.' }

# Execute the exact invocation recorded alongside the source manifest.
$record = Get-Content -LiteralPath (Join-Path $validation 'build-record.json') -Raw | ConvertFrom-Json
$uatCommand = @($record.uat_command)
$uatExitCode = -1
try {
    & $uatCommand[0] $uatCommand[1..($uatCommand.Count - 1)] 2>&1 | Tee-Object -FilePath (Join-Path $validation 'UAT.log')
    $uatExitCode = $LASTEXITCODE
}
finally {
    & $PythonPath $provenance finish --manifest $manifest --uat-exit-code $uatExitCode
    if ($LASTEXITCODE -ne 0) { throw 'Build or after-build source verification failed; inspect build-record.json and UAT.log.' }
}
if ($uatExitCode -ne 0) { throw "Shipping build failed with exit code $uatExitCode." }
Write-Output "Fresh Shipping archive: $(Join-Path $archive 'Windows')"
Write-Output "Verified source manifest: $manifest"
