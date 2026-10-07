param(
    [ValidateSet('Start','Collect')][string]$Action='Start',
    [ValidateSet('Outcomes','Retry','Offline','Restart')][string]$Case='Outcomes',
    [Parameter(Mandatory=$true)][string]$EvidenceRoot,
    [string]$EngineRoot=$env:UE_ENGINE_ROOT,
    [string]$NodePath='node',
    [ValidateRange(1024,65533)][int]$PortBase=18471
)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$validation=[IO.Path]::GetFullPath((Join-Path $project 'Saved/Validation'))
$evidence=if([IO.Path]::IsPathRooted($EvidenceRoot)){[IO.Path]::GetFullPath($EvidenceRoot)}else{[IO.Path]::GetFullPath((Join-Path $project $EvidenceRoot))}
if(!$evidence.StartsWith($validation+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'EvidenceRoot must be a fresh directory below this checkout Saved/Validation.'}
$project=$project.Replace('\','/');$evidence=$evidence.Replace('\','/')
$root=$evidence+'/'+$Case
$recordPath=$root+'/Process.json'

if($Action -eq 'Collect') {
    $record=Get-Content -LiteralPath $recordPath -Raw|ConvertFrom-Json
    $running=Get-Process -Id $record.GamePid -ErrorAction SilentlyContinue
    if($running) {
        $sameGameStart=[Math]::Abs(($running.StartTime.ToUniversalTime()-([DateTime]$record.GameStartedUtc).ToUniversalTime()).TotalSeconds)-lt 2
        if(!$sameGameStart){throw 'Game process identity changed; refusing to treat a reused PID as this audit.'}
        [pscustomobject]@{case=$Case;running=$true;pid=$record.GamePid;report=$record.Report}|ConvertTo-Json
        return
    }
    $stub=Get-Process -Id $record.StubPid -ErrorAction SilentlyContinue
    if($stub) {
        $sameStart=[Math]::Abs(($stub.StartTime.ToUniversalTime()-([DateTime]$record.StubStartedUtc).ToUniversalTime()).TotalSeconds)-lt 2
        if(!$sameStart -or [IO.Path]::GetFullPath($stub.Path) -ne [IO.Path]::GetFullPath($record.Node)){throw 'Receiver process identity changed; refusing to stop it.'}
        Stop-Process -Id $stub.Id
    }
    if(!(Test-Path -LiteralPath $record.Report)){throw ('Game exited without an audit report. Inspect '+$record.Log)}
    $report=Get-Content -LiteralPath $record.Report -Raw|ConvertFrom-Json
    $receipts=Get-Content -LiteralPath $record.Ledger -Raw|ConvertFrom-Json
    $summary=[pscustomobject]@{case=$Case;running=$false;passed=$report.passed;failures=$report.failures;seconds=$report.seconds;runs=$report.runs;delivery=$report.delivery;request_count=$receipts.requests.Count;report=$record.Report;ledger=$record.Ledger}
    $summary|ConvertTo-Json -Depth 8|Set-Content -LiteralPath ($root+'/Summary.json')
    $summary|ConvertTo-Json -Depth 8
    return
}

if([string]::IsNullOrWhiteSpace($EngineRoot)){throw 'Pass -EngineRoot or set UE_ENGINE_ROOT to the Unreal Engine installation.'}
$editor=[IO.Path]::GetFullPath((Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'))
if(!(Test-Path -LiteralPath $editor -PathType Leaf)){throw 'Development UnrealEditor-Cmd.exe was not found under EngineRoot.'}
$node=(Get-Command -Name $NodePath -CommandType Application -ErrorAction Stop|Select-Object -First 1).Source
$receiver=$project+'/Telemetry/tests/loopback-receiver.mjs'
if(!(Test-Path -LiteralPath $receiver -PathType Leaf)){throw 'Tracked loopback receiver is missing.'}
if(Test-Path -LiteralPath $root){throw 'Use each case once; preserve prior evidence instead of overwriting it.'}
New-Item -ItemType Directory -Path $root -Force|Out-Null
$userRoot=if($Case -eq 'Restart'){$evidence+'/Offline/User'}else{$root+'/User'}
if($Case -eq 'Restart' -and !(Test-Path -LiteralPath ($userRoot+'/Saved/Telemetry/Development/Automation/delivery-audit-restart.json'))){throw 'Offline case must finish first.'}
$port=switch($Case){'Outcomes'{$PortBase};'Retry'{$PortBase+1};default{$PortBase+2}}
$stubMode=switch($Case){'Retry'{'retry-first'};'Offline'{'offline'};default{'accept'}}
$ledger=if($Case -eq 'Restart'){$evidence+'/Offline/Receipts.json'}else{$root+'/Receipts.json'}
$stubArguments=@(('"'+$receiver+'"'),'--port',[string]$port,'--ledger',('"'+$ledger+'"'),'--mode',$stubMode)
$stub=Start-Process -FilePath $node -ArgumentList $stubArguments -WindowStyle Hidden -PassThru -RedirectStandardOutput ($root+'/receiver.stdout.log') -RedirectStandardError ($root+'/receiver.stderr.log')
$endpoint='http://127.0.0.1:'+ $port +'/collect-run'
$arguments=@(('"'+$project+'/ProjectRogue.uproject"'),'-game','-NullRHI','-unattended','-nosound','-nosplash','-nop4',
    ('"-DDC=(InstalledEnginePak,Audit=(Type=FileSystem,Path='+$evidence+'/DDC,ReadOnly=false))"'),
    ('"-UserDir='+$userRoot+'"'),('"-abslog='+$root+'/Run.log"'),'-RogueTelemetryDeliveryAudit',
    ('-RogueTelemetryAuditEndpoint='+$endpoint),('-RogueTelemetryAuditCase='+$Case.ToLowerInvariant()),
    ('"-RogueTelemetryAuditReceipts='+$ledger+'"'),('-RogueTelemetryAuditLabel='+$Case))
$game=Start-Process -FilePath $editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
$record=[pscustomobject]@{Case=$Case;GamePid=$game.Id;GameStartedUtc=$game.StartTime.ToUniversalTime().ToString('o');StubPid=$stub.Id;StubStartedUtc=$stub.StartTime.ToUniversalTime().ToString('o');Node=$node;UserRoot=$userRoot;Endpoint=$endpoint;Ledger=$ledger;Log=$root+'/Run.log';Report=$userRoot+'/Saved/Validation/TelemetryDelivery/'+$Case+'/Report.json';Arguments=$arguments}
$record|ConvertTo-Json -Depth 4|Set-Content -LiteralPath $recordPath
$record|ConvertTo-Json -Depth 4
