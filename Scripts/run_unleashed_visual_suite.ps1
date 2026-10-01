param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='UnleashedReview02',[ValidateRange(1,2)][int]$Concurrency=2,[switch]$Resume)
$ErrorActionPreference='Stop'
$project=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$folder=Join-Path $project ('Saved/Validation/'+$Label)
if((Test-Path -LiteralPath $folder) -and !$Resume){throw 'Preserve prior results; use a new label or explicitly resume this audit.'}
New-Item -ItemType Directory -Path $folder -Force | Out-Null
$scenes=@(
    @{Name='CrowdFull';Boss=$false;Reduced=$false;Invested=$false},
    @{Name='BossFull';Boss=$true;Reduced=$false;Invested=$true},
    @{Name='CrowdReduced';Boss=$false;Reduced=$true;Invested=$true},
    @{Name='BossReduced';Boss=$true;Reduced=$true;Invested=$true}
)
$active=@();$results=@();$next=0
function Read-Result($scene,$record){
    if(!(Test-Path -LiteralPath $record.Report)){throw ('Capture did not produce its report: '+$record.Report)}
    $report=Get-Content -LiteralPath $record.Report -Raw|ConvertFrom-Json
    return [pscustomobject]@{Scene=$scene.Name;Report=$record.Report;Clips=$report.clips.Count;Failures=$report.failures;Log=$record.Log}
}
while($next -lt $scenes.Count -or $active.Count -gt 0){
    while($next -lt $scenes.Count -and $active.Count -lt $Concurrency){
        $scene=$scenes[$next++];$sceneLabel=$Label+'-'+$scene.Name
        $existing=Join-Path $project ('Saved/Validation/AscensionRuns/'+$sceneLabel+'-Process.json')
        if($Resume -and (Test-Path -LiteralPath $existing)){
            $record=Get-Content -LiteralPath $existing -Raw|ConvertFrom-Json
            if($record.Label -ne $sceneLabel){throw 'Saved capture identity does not match its scene.'}
            $live=Get-CimInstance Win32_Process -Filter ('ProcessId='+$record.Pid)
            if($live -and $live.CommandLine -like ('*-RogueAscensionLabel='+$sceneLabel+' *')){
                $active+=@{Scene=$scene;Record=$record};continue
            }
            $results+=Read-Result $scene $record;continue
        }
        $record=(& (Join-Path $PSScriptRoot 'run_ascension_review.ps1') -Label $sceneLabel -Boss:$scene.Boss -Reduced:$scene.Reduced -Invested:$scene.Invested -AllowConcurrentAudits | Out-String | ConvertFrom-Json)
        $active+=@{Scene=$scene;Record=$record}
    }
    $remaining=@()
    foreach($item in $active){
        $live=Get-CimInstance Win32_Process -Filter ('ProcessId='+$item.Record.Pid)
        if($live -and $live.CommandLine -like ('*-RogueAscensionLabel='+$item.Record.Label+' *')){$remaining+=$item}
        else{$results+=Read-Result $item.Scene $item.Record}
    }
    $active=$remaining
    [pscustomobject]@{Status='running';Active=@($active|ForEach-Object {$_.Scene.Name});Completed=$results}|ConvertTo-Json -Depth 6|Set-Content -LiteralPath (Join-Path $folder 'Progress.json')
    if($active.Count -gt 0){Start-Sleep -Seconds 2}
}
$results|ConvertTo-Json -Depth 6|Set-Content -LiteralPath (Join-Path $folder 'Results.json')
$failureCount=($results|Measure-Object -Property Failures -Sum).Sum
[pscustomobject]@{Status=$(if($failureCount -gt 0){'completed_with_failures'}else{'completed'});Completed=$results}|ConvertTo-Json -Depth 6|Set-Content -LiteralPath (Join-Path $folder 'Progress.json')
if($failureCount -gt 0){exit 1}
