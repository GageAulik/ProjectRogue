param(
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='Passage01',
    [ValidateSet('MaxBefore','BudgetBefore','MaxAfter','BudgetAfter','Reported','Repeat')]
    [string[]]$Stages=@('MaxBefore','BudgetBefore','MaxAfter','BudgetAfter','Reported','Repeat'),
    [switch]$ParallelAudit
)
$ErrorActionPreference='Stop'
$runner=Join-Path $PSScriptRoot 'run_evolution_max_damage_audit.ps1'
$PSDefaultParameterValues['run_evolution_max_damage_audit.ps1:AllowNativeValidationConcurrent']=$true
$PSDefaultParameterValues['run_evolution_max_damage_audit.ps1:ParallelAudit']=$ParallelAudit.IsPresent
# Focused paired samples, not another unbounded exhaustive matrix. All runs
# use identical fixtures/seed/window on each side and retain raw ledgers.
foreach($legacy in @($true,$false)){
    $side=if($legacy){'Before'}else{'After'}
    if($Stages -contains ('Max'+$side)){
        & $runner -Label ($Label+'-Max-'+$side) -Parent 'BirdSwarm,StoneWard' -Scenario 'single,movingboss,mortal250,durable250' -Full -Seconds 20 -Warmup 3 -LegacyPowerBalance:$legacy -LegacyEnemyHealth
    }
    if($Stages -contains ('Budget'+$side)){foreach($budget in @('early','mid','late')){
        & $runner -Label ($Label+'-'+$budget+'-'+$side) -Parent 'BirdSwarm,StoneWard' -Scenario 'small8,approach64' -Spec Potency -Budget $budget -Full -Seconds 15 -Warmup 3 -LegacyPowerBalance:$legacy -LegacyEnemyHealth
    }}
}
if($Stages -contains 'Reported'){
foreach($arm in @('Before','HealthOnly','Combined')){
    & $runner -Label ($Label+'-Reported-'+$arm) -Parent 'BirdSwarm,StoneWard' -Scenario 'approach64,movingboss' -Spec Potency -Full -Seconds 20 -Warmup 3 -ReportedKeiana -Seed 1744205634 -LegacyPowerBalance:($arm -ne 'Combined') -LegacyEnemyHealth:($arm -eq 'Before')
}
& $runner -Label ($Label+'-Reported-PowerOnly') -Parent 'BirdSwarm,StoneWard' -Scenario 'approach64,movingboss' -Spec Potency -Full -Seconds 20 -Warmup 3 -ReportedKeiana -Seed 1744205634 -LegacyEnemyHealth
}
if($Stages -contains 'Repeat'){
foreach($legacy in @($true,$false)){
    $side=if($legacy){'Before'}else{'After'}
    & $runner -Label ($Label+'-Repeat-'+$side) -Parent 'BirdSwarm,StoneWard' -Scenario 'single,durable250' -Spec Potency -Full -Seconds 20 -Warmup 3 -Seed 131071 -LegacyPowerBalance:$legacy -LegacyEnemyHealth
}
}
