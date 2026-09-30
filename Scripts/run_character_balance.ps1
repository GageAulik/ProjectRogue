param(
    [Parameter(Mandatory=$true)][string]$Label,
    [string]$CasesFile,
    [int]$Seed=170218,
    [ValidateSet('ShoresOfStyx','AshenDunes')][string]$Map='ShoresOfStyx',
    [ValidateRange(1,4)][int]$Parallel=4
)
$ErrorActionPreference='Stop'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Supply a unique simple label.'}
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$root=Join-Path $project ('Saved/Validation/CharacterBalance/'+$Label)
if(Test-Path -LiteralPath $root){throw 'Output exists; preserve evidence with a new label.'}
$characters=@('FallenHoplite','Hecate','Atalanta','StyxWolf')
$profiles=@('Baseline','Gear','Talents','Combined','Signature')
$cases=@()
if($CasesFile){$cases=@(Get-Content -LiteralPath $CasesFile -Raw | ConvertFrom-Json)}
else {
    foreach($profile in $profiles){foreach($character in $characters){
        $cases+=[pscustomobject]@{Character=$character;Profile=$profile;Seed=$Seed}
    }}
}
if(!$cases.Count -or $cases.Count -gt 20){throw 'Run 1–20 explicitly selected cases per batch.'}
$names=@{}
foreach($case in $cases){
    if($case.Character -notin $characters -or $case.Profile -notin $profiles){throw 'Unknown case.'}
    $name=$case.Character+'-'+$case.Profile+'-'+$case.Seed
    if($names.ContainsKey($name)){throw 'Duplicate case.'};$names[$name]=$true
}
New-Item -ItemType Directory -Path $root | Out-Null
$cases | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $root 'Cases.json') -Encoding UTF8
$inputs=@(Get-ChildItem -LiteralPath (Join-Path $project 'Source/ProjectRogue') -File | ForEach-Object {
    [pscustomobject]@{Path=$_.FullName;SHA256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
})
$inputs | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $root 'SourceHashes.json') -Encoding UTF8
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$active=@();$results=@();$next=0
function Save-State {
    [pscustomobject]@{Requested=$cases.Count;Completed=$results.Count;Next=$next;Active=@($active | ForEach-Object {
        [pscustomobject]@{Case=$_.Name;Pid=$_.Process.Id;Started=$_.Started.ToString('o');Log=$_.Log}
    })} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $root 'State.json') -Encoding UTF8
    ConvertTo-Json -InputObject @($results) -Depth 30 | Set-Content -LiteralPath (Join-Path $root 'Results.json') -Encoding UTF8
}
while($next -lt $cases.Count -or $active.Count){
    while($next -lt $cases.Count -and $active.Count -lt $Parallel){
        $case=$cases[$next];$next++
        $name=$case.Character+'-'+$case.Profile+'-'+$case.Seed
        $user=Join-Path $root ($name+'-User');$log=Join-Path $root ($name+'.log')
        $arguments=@(('"'+$project+'/ProjectRogue.uproject"'),'-game','-unattended','-NullRHI','-benchmark','-fps=60','-nosound','-nosplash','-nop4',
            '-RogueBalance','-RogueBalanceFullFlow',('-RogueBalanceComparison='+$case.Profile),('-RogueBalanceCharacter='+$case.Character),
            ('-RogueBalanceMap='+$Map),
            '-RogueBalanceCharacterLevel=25','-RogueBalanceGearLevel=6','-RogueBalanceDifficulty=0','-RogueBalanceQuestCount=0','-RogueBalanceRestlessHost=0',
            ('-RogueRunSeed='+$case.Seed),('-RogueBalanceLabel='+$name),('-UserDir="'+$user+'"'),('-abslog="'+$log+'"'))
        $process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
        $active+=@([pscustomobject]@{Name=$name;Case=$case;Process=$process;Started=Get-Date;Log=$log;
            Report=(Join-Path $user ('Saved/Validation/ChronicleBalance/'+$name+'/'+$case.Character+'/Report.json'))})
        $arguments | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $root ($name+'-Arguments.json')) -Encoding UTF8
        Save-State
    }
    foreach($job in @($active)){
        $job.Process.Refresh()
        $timedOut=((Get-Date)-$job.Started).TotalSeconds -gt 900
        if(!$job.Process.HasExited -and !$timedOut){continue}
        if($timedOut -and !$job.Process.HasExited){Stop-Process -Id $job.Process.Id;$job.Process.WaitForExit()}
        $status='complete';$result=$null;$errorText=$null
        try {
            if($timedOut){throw '15-minute wall-clock timeout.'}
            if($job.Process.ExitCode -ne 0){throw ('Process exit '+$job.Process.ExitCode)}
            $data=Get-Content -LiteralPath $job.Report -Raw | ConvertFrom-Json
            if(@($data.results).Count -ne 1){throw 'Expected exactly one attempt.'}
            $result=$data.results[0]
            if($result.diagnostic_life -ne 0 -or $result.invalid_choice_offers -ne 0 -or $result.invalid_acquisition_changes -ne 0){throw 'Invalid combat or reward fixture.'}
        } catch {$status='failed';$errorText=$_.Exception.Message}
        $results+=@([pscustomobject]@{Case=$job.Name;Character=$job.Case.Character;Profile=$job.Case.Profile;Seed=$job.Case.Seed;
            Status=$status;Error=$errorText;Report=$job.Report;Result=$result})
        $active=@($active | Where-Object {$_.Name -ne $job.Name})
        Save-State
    }
    if($active.Count){Start-Sleep -Milliseconds 1000}
}
$failed=@($results | Where-Object Status -eq 'failed').Count
[pscustomobject]@{Completed=$results.Count-$failed;Failed=$failed;Total=$cases.Count;Parallel=$Parallel;
    Method='Fixed-step real combat, isolated profiles, no quest tracker, no diagnostic health or retries.'} |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $root 'Complete.json') -Encoding UTF8
Write-Output ('Completed '+($results.Count-$failed)+'/'+$cases.Count+' cases; '+$failed+' failed. Results: '+$root)
if($failed){exit 1}
