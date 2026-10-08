param(
    [Parameter(Mandatory=$true)][string]$Label,
    [string]$Character='all', [string]$Build='all', [string]$Boss='all', [string]$Mode='all',
    [int]$Limit=2147483647, [int]$Seed=933271,
    [int]$Seconds=60, [int]$FightSeconds=150, [int]$CaseTimeout=180, [int]$StallTimeout=300,
    [double]$TalosHP=8000000, [double]$AeacusHP=12000000, [switch]$ProductionHP,
    [switch]$MatchedInvestment
)
$ErrorActionPreference='Stop'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a unique simple label.'}
foreach($filter in @($Character,$Build,$Boss,$Mode)){if($filter -notmatch '^[A-Za-z0-9_,]+$'){throw 'Invalid case filter.'}}
if($Limit -lt 1 -or $Seconds -lt 15 -or $Seconds -gt 120 -or $FightSeconds -lt 30 -or $FightSeconds -gt 240 -or $CaseTimeout -lt 10 -or $StallTimeout -lt $CaseTimeout){throw 'Invalid bounded audit limits.'}
if($TalosHP -lt 1 -or $AeacusHP -lt 1 -or [double]::IsNaN($TalosHP) -or [double]::IsInfinity($TalosHP) -or [double]::IsNaN($AeacusHP) -or [double]::IsInfinity($AeacusHP)){throw 'Invalid health target.'}
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..')).Replace('\','/')
$root=Join-Path $project ('Saved/Validation/BossBalance/'+$Label)
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
if(Test-Path -LiteralPath $root){throw 'Output exists; use a new label to preserve prior evidence.'}
$running=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'})
if($running.Count){throw 'Close other ProjectRogue editors or packaged games before this isolated audit.'}
New-Item -ItemType Directory -Path $root | Out-Null

# Native worlds use detached progression and art-preview EndRun suppression.
# UserDir also protects against any incidental engine/game-instance preferences.
# Only existing player data is hashed; never recursively search an absent path.
function Get-PlayerSnapshot {
    # Parenthesize each path expression: a bare + expression in a comma array
    # can concatenate the whole array and silently select no existing folders.
    $paths=@(
        (Join-Path $project 'Saved/SaveGames'),
        (Join-Path $project 'Saved/Config/WindowsEditor'),
        (Join-Path $project 'Saved/Config/Windows'),
        (Join-Path $project 'Packaged/Windows/ProjectRogue/Saved/SaveGames'),
        (Join-Path $project 'Packaged/Windows/ProjectRogue/Saved/Config/Windows'),
        (Join-Path $env:LOCALAPPDATA 'ProjectRogue/Saved/SaveGames'),
        (Join-Path $env:LOCALAPPDATA 'ProjectRogue/Saved/Config/Windows'),
        # Sandboxed processes can redirect LOCALAPPDATA into a package's AC
        # folder. Also protect the signed-in user's real packaged-game saves.
        (Join-Path $env:USERPROFILE 'AppData/Local/ProjectRogue/Saved/SaveGames'),
        (Join-Path $env:USERPROFILE 'AppData/Local/ProjectRogue/Saved/Config/Windows')
    )
    $rows=@()
    foreach($folder in $paths){if(Test-Path -LiteralPath $folder){
        foreach($file in Get-ChildItem -LiteralPath $folder -File -Recurse){
            if($file.Extension -eq '.sav' -or $file.Name -match '(RogueSettings|GameUserSettings|RogueProgression|RogueProfile)'){
                $rows += [pscustomobject]@{Path=$file.FullName;Bytes=$file.Length;SHA256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash}
            }
        }
    }}
    $rows=@($rows | Sort-Object Path -Unique)
    $saveCount=@($rows | Where-Object {[IO.Path]::GetExtension($_.Path) -eq '.sav'}).Count
    if($rows.Count -eq 0 -or $saveCount -eq 0){throw 'No existing player profiles were captured; zero files cannot establish preservation.'}
    foreach($folder in $paths){if($folder -match '[\\/]SaveGames$' -and (Test-Path -LiteralPath $folder)){
        $expected=@(Get-ChildItem -LiteralPath $folder -File -Filter '*.sav' -Recurse)
        foreach($file in $expected){if(!($rows | Where-Object {$_.Path -eq $file.FullName})){throw 'An existing player-profile file was omitted from the preservation snapshot.'}}
    }}
    return $rows
}
$before=@(Get-PlayerSnapshot)
$before | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath ($root+'/PlayerFilesBefore.json') -Encoding UTF8
$revision=(& git -c ('safe.directory='+$project) -C $project rev-parse HEAD)
if($LASTEXITCODE -ne 0){throw 'Unable to record source revision.'}
$status=(& git -c ('safe.directory='+$project) -C $project status --short)
if($LASTEXITCODE -ne 0){throw 'Unable to record source working state.'}
[pscustomobject]@{SourceCommit=$revision;WorkingChanges=@($status);Seed=$Seed;CreatedUtc=[DateTime]::UtcNow.ToString('o');EditorModuleSHA256=(Get-FileHash -LiteralPath ($project+'/Binaries/Win64/UnrealEditor-ProjectRogue.dll')).Hash} |
    ConvertTo-Json -Depth 5 | Set-Content -LiteralPath ($root+'/SourceState.json') -Encoding UTF8
@(Get-ChildItem -LiteralPath ($project+'/Source/ProjectRogue') -File | ForEach-Object {[pscustomobject]@{Path=$_.Name;SHA256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}}) |
    ConvertTo-Json -Depth 3 | Set-Content -LiteralPath ($root+'/SourceHashes.json') -Encoding UTF8
$culture=[Globalization.CultureInfo]::InvariantCulture
$arguments=@(('"'+$project+'/ProjectRogue.uproject"'),'-unattended','-NullRHI','-nosound','-nosplash','-nop4',
    ('-UserDir="'+$root+'/User"'),('-abslog="'+$root+'/Editor.log"'),
    '-ExecCmds="Automation RunTests ProjectRogue.Balance.CompleteBuildBossAudit"',
    '-TestExit="Automation Test Queue Empty"',('-ReportExportPath="'+$root+'/Automation"'),
    '-RogueBossBalanceAudit',('-RogueBossAuditOutput="'+$root+'"'),('-RogueBossAuditSeed='+$Seed),('-RogueBossAuditLimit='+$Limit),
    ('-RogueBossAuditCharacter='+$Character),('-RogueBossAuditBuild='+$Build),('-RogueBossAuditBoss='+$Boss),('-RogueBossAuditMode='+$Mode),
    ('-RogueBossAuditSeconds='+$Seconds),('-RogueBossAuditFightSeconds='+$FightSeconds),('-RogueBossAuditTimeout='+$CaseTimeout),
    ('-RogueBossAuditTalosHP='+$TalosHP.ToString($culture)),('-RogueBossAuditAeacusHP='+$AeacusHP.ToString($culture)))
if($ProductionHP){$arguments+='-RogueBossAuditProductionHP'}
if($MatchedInvestment){$arguments+='-RogueBossAuditMatchedInvestment'}
$arguments | ConvertTo-Json | Set-Content -LiteralPath ($root+'/Arguments.json') -Encoding UTF8
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$started=[DateTime]::UtcNow
[pscustomobject]@{Pid=$process.Id;StartedUtc=$started.ToString('o');Output=$root} | ConvertTo-Json | Set-Content -LiteralPath ($root+'/Process.json') -Encoding UTF8
$stalled=$false
while(!$process.HasExited){
    Start-Sleep -Seconds 2
    $process.Refresh()
    $latest=$started
    foreach($path in @(($root+'/Progress.json'),($root+'/Report.json'))){if(Test-Path -LiteralPath $path){$t=(Get-Item -LiteralPath $path).LastWriteTimeUtc;if($t -gt $latest){$latest=$t}}}
    if(!$process.HasExited -and ([DateTime]::UtcNow-$latest).TotalSeconds -gt $StallTimeout){$stalled=$true;Stop-Process -Id $process.Id;$process.WaitForExit()}
}
[pscustomobject]@{ExitCode=$process.ExitCode;Stalled=$stalled;WallSeconds=([DateTime]::UtcNow-$started).TotalSeconds;Output=$root} |
    ConvertTo-Json | Set-Content -LiteralPath ($root+'/ProcessResult.json') -Encoding UTF8
$after=@(Get-PlayerSnapshot)
$after | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath ($root+'/PlayerFilesAfter.json') -Encoding UTF8
$preserved=$before.Count -gt 0 -and $before.Count -eq $after.Count
$comparisons=@(foreach($file in $before){$found=@($after | Where-Object {$_.Path -eq $file.Path});$equal=$found.Count -eq 1 -and $found[0].SHA256 -eq $file.SHA256 -and $found[0].Bytes -eq $file.Bytes;if(!$equal){$preserved=$false};[pscustomobject]@{Path=$file.Path;BytesEqual=$equal}})
[pscustomobject]@{AllPreserved=$preserved;Count=$before.Count;Files=$comparisons} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath ($root+'/PlayerDataPreservation.json') -Encoding UTF8
if(!$preserved){throw "Player data preservation check failed; evidence in $root"}
if($stalled){throw "Audit stalled; partial evidence preserved in $root"}
if($process.ExitCode -ne 0){throw "Editor returned $($process.ExitCode); evidence in $root"}
if(!(Test-Path -LiteralPath ($root+'/Report.json'))){throw 'No final boss report was written.'}
$report=Get-Content -LiteralPath ($root+'/Report.json') -Raw | ConvertFrom-Json
if(!$report.complete -or $report.failed -gt 0){throw "Boss audit reported $($report.failed) failures; partial evidence in $root"}
Write-Output ('Boss audit completed: '+$root)
