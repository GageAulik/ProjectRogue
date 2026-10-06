param(
    [Parameter(Mandatory=$true)][string]$Label,
    [string]$Parent='', [string]$Scenario='', [string]$Spec='all', [string]$Branch='all',
    [ValidateSet('max','early','mid','late')][string]$Budget='max',
    [int]$Seed=933271, [int]$Limit=6, [switch]$Full,
    [int]$Seconds=30, [int]$Warmup=5, [int]$CaseTimeout=120,
    [int]$StallTimeout=300, [switch]$ParallelAudit,
    [switch]$LegacyPowerBalance, [switch]$LegacyEnemyHealth, [switch]$ReportedKeiana,
    [switch]$LegacyWeaponPacing,
    [switch]$AllowNativeValidationConcurrent
)
$ErrorActionPreference='Stop'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a unique simple label.'}
if($Parent -notmatch '^[A-Za-z0-9_,.]*$' -or $Scenario -notmatch '^[A-Za-z0-9_,]*$' -or $Spec -notin @('all','Potency','Breadth') -or $Branch -notmatch '^(all|[012](,[012])*)$'){throw 'Invalid case filter.'}
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..')).Replace('\','/')
$root=Join-Path $project ('Saved/Validation/EvolutionMaxDamage/'+$Label)
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
if(Test-Path -LiteralPath $root){throw 'Output exists; use a new label to preserve evidence.'}
$processes=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'})
$editors=@($processes | Where-Object {
    $_.Name -match '^UnrealEditor' -and !($AllowNativeValidationConcurrent -and $_.Name -eq 'UnrealEditor-Cmd.exe' -and
        $_.CommandLine -match '\-NullRHI' -and $_.CommandLine -match '\-unattended' -and
        $_.CommandLine -match '\-UserDir=B:/Rogue/ProjectRogue/Saved/Validation/MourningCauseway/Runs/' -and
        $_.CommandLine -match 'Automation RunTests ProjectRogue')
})
if($editors.Count){
    if(!$ParallelAudit -or $editors.Count -ge 4 -or ($editors | Where-Object {
        $_.Name -ne 'UnrealEditor-Cmd.exe' -or $_.CommandLine -notmatch 'RogueMaxAuditOutput=' -or
        $_.CommandLine -notmatch '-NullRHI' -or $_.CommandLine -notmatch '-unattended'
    })){throw 'Another editor is running, or the four-process audit limit has been reached.'}
}
New-Item -ItemType Directory -Path $root | Out-Null
$processes | Select-Object Name,ProcessId | ConvertTo-Json | Set-Content -LiteralPath ($root+'/ConcurrentProcesses.json') -Encoding UTF8
$source=@(Get-ChildItem -LiteralPath ($project+'/Source/ProjectRogue') -File | ForEach-Object {
    [pscustomobject]@{Path=$_.Name;SHA256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
})
$source | ConvertTo-Json | Set-Content -LiteralPath ($root+'/SourceHashes.json') -Encoding UTF8
$revision=(& git -c ('safe.directory='+$project) -C $project rev-parse HEAD)
if($LASTEXITCODE -ne 0){throw 'Unable to record the audited source revision.'}
$status=(& git -c ('safe.directory='+$project) -C $project status --short)
if($LASTEXITCODE -ne 0){throw 'Unable to record the source working state.'}
[pscustomobject]@{SourceCommit=$revision;WorkingChanges=@($status);Seed=$Seed;CreatedUtc=[DateTime]::UtcNow.ToString('o');EditorModuleSHA256=(Get-FileHash -LiteralPath ($project+'/Binaries/Win64/UnrealEditor-ProjectRogue.dll')).Hash} |
    ConvertTo-Json -Depth 5 | Set-Content -LiteralPath ($root+'/SourceState.json') -Encoding UTF8
$arguments=@(('"'+$project+'/ProjectRogue.uproject"'),'-unattended','-NullRHI','-nosound','-nosplash','-nop4',
    ('-UserDir="'+$root+'/User"'),('-abslog="'+$root+'/Editor.log"'),
    '-ExecCmds="Automation RunTests ProjectRogue.Evolutions.MaxDamageAudit"',
    '-TestExit="Automation Test Queue Empty"',('-ReportExportPath="'+$root+'/Automation"'),
    ('-RogueMaxAuditOutput="'+$root+'"'),('-RogueMaxAuditSeed='+$Seed),('-RogueMaxAuditSpec='+$Spec),('-RogueMaxAuditBranch='+$Branch),
    ('-RogueMaxAuditSeconds='+$Seconds),('-RogueMaxAuditWarmup='+$Warmup),('-RogueMaxAuditTimeout='+$CaseTimeout),('-RogueMaxAuditBudget='+$Budget))
if($Parent){$arguments+=('-RogueMaxAuditParent='+$Parent)}
if($LegacyPowerBalance){$arguments+='-RogueLegacyPowerBalance'}
if($LegacyEnemyHealth){$arguments+='-RogueLegacyEnemyHealth'}
if($LegacyWeaponPacing){$arguments+='-RogueLegacyWeaponPacing'}
if($ReportedKeiana){$arguments+=('-RogueReportedBuild="'+$project+'/Scripts/Fixtures/ReportedKeiana-0.25.1.json"')}
if($Scenario){$arguments+=('-RogueMaxAuditScenario='+$Scenario)}
if($Full){$arguments+='-RogueMaxAuditFull'}else{$arguments+=('-RogueMaxAuditLimit='+$Limit)}
$arguments | ConvertTo-Json | Set-Content -LiteralPath ($root+'/Arguments.json') -Encoding UTF8
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$started=[DateTime]::UtcNow
[pscustomobject]@{Pid=$process.Id;StartedUtc=$started.ToString('o');Output=$root} |
    ConvertTo-Json | Set-Content -LiteralPath ($root+'/Process.json') -Encoding UTF8
$timedOut=$false
while(!$process.HasExited){
    Start-Sleep -Seconds 2
    $process.Refresh()
    $latest=$started
    foreach($path in @(($root+'/Progress.json'),($root+'/Results.jsonl'))){
        if(Test-Path -LiteralPath $path){$modified=(Get-Item -LiteralPath $path).LastWriteTimeUtc;if($modified -gt $latest){$latest=$modified}}
    }
    if(!$process.HasExited -and ([DateTime]::UtcNow-$latest).TotalSeconds -gt $StallTimeout){
        $timedOut=$true
        Stop-Process -Id $process.Id
        $process.WaitForExit()
    }
}
[pscustomobject]@{ExitCode=$process.ExitCode;Stalled=$timedOut;WallSeconds=([DateTime]::UtcNow-$started).TotalSeconds;Output=$root} |
    ConvertTo-Json | Set-Content -LiteralPath ($root+'/ProcessResult.json') -Encoding UTF8
if($timedOut){throw "Audit process stalled for $StallTimeout seconds; partial evidence preserved in $root"}
if($process.ExitCode -ne 0){throw "Editor returned $($process.ExitCode); evidence in $root"}
if(!(Test-Path -LiteralPath ($root+'/Report.json'))){throw 'No final audit report was written.'}
$result=Get-Content -Raw -LiteralPath ($root+'/Report.json') | ConvertFrom-Json
if(!$result.complete -or $result.failed -gt 0){throw "Audit reported $($result.failed) failures; evidence preserved in $root"}
Write-Output ('Audit completed: '+$root)
