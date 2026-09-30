[CmdletBinding(SupportsShouldProcess)]
param(
    [string]$Label = ('HostFlow-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [guid]::NewGuid().ToString('N').Substring(0, 6)),
    [ValidateSet(0, 5)][int]$HostRank = 0,
    [ValidateRange(0, 1000000)][double]$DiagnosticLife = 0,
    [ValidateSet('FallenHoplite', 'StyxWolf', 'Atalanta', 'Hecate')][string]$Character = 'FallenHoplite',
    [int]$Seed = 170218,
    [string]$Executable = 'B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe',
    [switch]$Packaged
)
$ErrorActionPreference = 'Stop'
if ($Packaged) { throw 'This accelerated full-flow harness requires the Editor runtime. Shipping disables benchmark/FPS switches; use the packaged visual and crowd audits for Shipping validation.' }
# Unattended balance mode creates a transient profile and refuses a persistent
# profile. UserDir additionally isolates all engine/config/output files.
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if ($Label -notmatch '^[A-Za-z0-9_-]+$') { throw 'Use a unique label containing only letters, digits, underscores and hyphens.' }
if (!(Test-Path -LiteralPath $Executable -PathType Leaf)) { throw 'Requested executable does not exist.' }
$validation = Join-Path $project 'Saved/Validation/HostFlow'
$userDir = Join-Path $validation ($Label + 'User')
$log = Join-Path $project ('Saved/Logs/HostFlow-' + $Label + '.log')
$processRecord = Join-Path $validation ($Label + '-Process.json')
$report = Join-Path $userDir ('Saved/Validation/ChronicleBalance/' + $Label + '/' + $Character + '/Report.json')
foreach ($path in @($userDir, $log, $processRecord)) {
    if (Test-Path -LiteralPath $path) { throw 'Choose a new label to preserve previous results.' }
}
$arguments = @()
if (!$Packaged) { $arguments += ('"' + (Join-Path $project 'ProjectRogue.uproject') + '"') }
$arguments += @(
    '-game', '-unattended', '-NullRHI', '-benchmark', '-fps=60', '-nosound', '-nosplash', '-nop4',
    '-RogueBalance', '-RogueBalanceFullFlow', '-RogueBalanceProfile=Veteran',
    '-RogueBalanceCharacterLevel=50', '-RogueBalanceGearLevel=20', '-RogueBalanceQuestCount=100',
    '-RogueBalanceDifficulty=0', ('-RogueBalanceRestlessHost=' + $HostRank),
    ('-RogueBalanceCharacter=' + $Character), ('-RogueRunSeed=' + $Seed),
    ('-RogueBalanceLabel=' + $Label), ('-UserDir="' + $userDir + '"'), ('-abslog="' + $log + '"')
)
if ($DiagnosticLife -gt 0) {
    $arguments += ('-RogueBalanceDiagnosticLife=' + $DiagnosticLife.ToString('R', [Globalization.CultureInfo]::InvariantCulture))
}
$record = [ordered]@{
    Pid = $null; Label = $Label; HostRank = $HostRank; DiagnosticLife = $DiagnosticLife
    Character = $Character; Seed = $Seed; UserDir = $userDir; Log = $log; Report = $report
    Executable = $Executable; Packaged = [bool]$Packaged; Arguments = $arguments
    Method = 'Configured Veteran fixture: character level 50, gear level 20, 100 completed quests. Actual movement, combat, scroll collection and eligible choices; no persistent profile. Diagnostic Life, when positive, is coverage only and not survival evidence.'
}
# -WhatIf inspects the exact invocation without querying processes or writing files.
if (!$PSCmdlet.ShouldProcess($Label, 'Launch isolated unattended full-run flow')) {
    [pscustomobject]$record | ConvertTo-Json -Depth 4
    return
}
if (Get-CimInstance Win32_Process | Where-Object {
    $_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'
}) { throw 'Another ProjectRogue game/editor is running. Finish it before launching this flow.' }
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$process = Start-Process -FilePath $Executable -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record.Pid = $process.Id
[pscustomobject]$record | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $processRecord -Encoding UTF8
[pscustomobject]$record | ConvertTo-Json -Depth 4
