param([string]$Label, [ValidateSet('Before','After')][string]$Pass = 'After', [int]$Seed=170218,
    [ValidateSet('All','Fresh','Intermediate','Veteran')][string]$Tier='All',
    [ValidateSet('All','FallenHoplite','Hecate','Atalanta','StyxWolf')][string]$Character='All',
    [ValidateRange(0,5)][int]$HostRank=0)
$ErrorActionPreference = 'Stop'
if ($Label -notmatch '^[A-Za-z0-9_-]+$') { throw 'Supply a unique simple label.' }
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$root = Join-Path $project ('Saved/Validation/ScarcityBalance/' + $Label)
if (Test-Path -LiteralPath $root) { throw 'Output exists. Preserve results with a new label.' }
New-Item -ItemType Directory -Path $root | Out-Null
$editor = 'B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$results = @()
$tierCases = if ($Tier -eq 'All') {@('Fresh','Intermediate','Veteran')} else {@($Tier)}
$characterCases = if ($Character -eq 'All') {@('FallenHoplite','Hecate','Atalanta','StyxWolf')} else {@($Character)}
foreach ($tier in $tierCases) {
  foreach ($character in $characterCases) {
    $case = $tier + '-' + $character
    $userDir = Join-Path $root ($case + '-User')
    $log = Join-Path $root ($case + '.log')
    $arguments = @(('"' + $project + '/ProjectRogue.uproject"'), '-game', '-unattended', '-NullRHI', '-benchmark', '-fps=60', '-nosound', '-nosplash', '-nop4', '-RogueBalance', '-RogueBalanceFullFlow', ('-RogueBalanceCharacter=' + $character), '-RogueRunSeed=170218', ('-RogueBalanceLabel=' + $case), ('-UserDir="' + $userDir + '"'), ('-abslog="' + $log + '"'))
    if ($tier -ne 'Fresh') {
      $level = if ($tier -eq 'Veteran') {50} else {15}
      $gear = if ($tier -eq 'Veteran') {20} else {6}
      $quests = if ($tier -eq 'Veteran') {100} else {20}
      $arguments += @('-RogueBalanceProfile=Veteran', ('-RogueBalanceCharacterLevel=' + $level), ('-RogueBalanceGearLevel=' + $gear), ('-RogueBalanceQuestCount=' + $quests), '-RogueBalanceDifficulty=0')
    }
    $arguments = $arguments | Where-Object {$_ -ne '-RogueRunSeed=170218'}
    $arguments += @(('-RogueRunSeed='+$Seed),('-RogueBalanceRestlessHost='+$HostRank))
    $process = Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
    [pscustomobject]@{Pid=$process.Id; Case=$case; Pass=$Pass; Arguments=$arguments} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $root 'ActiveProcess.json') -Encoding UTF8
    if (!$process.WaitForExit(900000)) { Stop-Process -Id $process.Id; throw ('Timed out: ' + $case) }
    $report = Join-Path $userDir ('Saved/Validation/ChronicleBalance/' + $case + '/' + $character + '/Report.json')
    if (!(Test-Path -LiteralPath $report)) { throw ('Missing report: ' + $case + ', exit ' + $process.ExitCode) }
    $data = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
    $results += [pscustomobject]@{Case=$case; Pass=$Pass; Seed=$Seed; HostRank=$HostRank; Report=$report; Results=$data.results}
    $results | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath (Join-Path $root 'Results.json') -Encoding UTF8
  }
}
[pscustomobject]@{Complete=$true;Cases=$results.Count;Pass=$Pass;Method='Fixed-step autonomous bot; fresh plus earned retries, or explicit level/gear/quest fixtures. Not a human win-rate estimate. Same seed and driver before/after.'} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $root 'Complete.json') -Encoding UTF8
