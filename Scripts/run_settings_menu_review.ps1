param(
    [ValidateSet('Start','Collect')][string]$Action='Start',
    [Parameter(Mandatory=$true)][string]$EvidenceRoot,
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='Standard',
    [ValidateRange(1280,5120)][int]$Width=1920,
    [ValidateRange(720,2160)][int]$Height=1080,
    [ValidateSet('1','1.35')][string]$TextScale='1',
    [switch]$SoftwareRender,
    [switch]$SharedDerivedData,
    [string]$EngineRoot='B:/Unreal Engine/UE_5.8'
)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$validation=[IO.Path]::GetFullPath((Join-Path $project 'Saved/Validation'))
$evidence=if([IO.Path]::IsPathRooted($EvidenceRoot)){[IO.Path]::GetFullPath($EvidenceRoot)}else{[IO.Path]::GetFullPath((Join-Path $project $EvidenceRoot))}
if(!$evidence.StartsWith($validation+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'EvidenceRoot must be below this checkout Saved/Validation.'}
$root=Join-Path $evidence $Label
$recordPath=Join-Path $root 'Process.json'

function Get-ProtectedFiles {
    $files=[System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach($savedRoot in @((Join-Path $project 'Saved'),(Join-Path $project 'Packaged/Windows/ProjectRogue/Saved'))){
        foreach($relative in @('SaveGames','Reports','PlaytestReports','Telemetry')){
            $directory=Join-Path $savedRoot $relative
            if(Test-Path -LiteralPath $directory){Get-ChildItem -LiteralPath $directory -File -Recurse | ForEach-Object {[void]$files.Add($_.FullName)}}
        }
        foreach($relative in @('Config/Windows/GameUserSettings.ini','Config/WindowsEditor/GameUserSettings.ini','Config/Windows/Game.ini','Config/WindowsEditor/Game.ini')){
            $path=Join-Path $savedRoot $relative
            if(Test-Path -LiteralPath $path){[void]$files.Add([IO.Path]::GetFullPath($path))}
        }
    }
    @(foreach($path in $files){$item=Get-Item -LiteralPath $path;[pscustomobject]@{path=$item.FullName;bytes=$item.Length;sha256=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash}})
}

if($Action -eq 'Collect'){
    $record=Get-Content -LiteralPath $recordPath -Raw | ConvertFrom-Json
    $process=Get-Process -Id $record.pid -ErrorAction SilentlyContinue
    if($process){
        if([Math]::Abs(($process.StartTime.ToUniversalTime()-([DateTime]$record.started_utc).ToUniversalTime()).TotalSeconds)-ge 2){throw 'Process identity changed; refusing to interpret a reused process ID.'}
        [pscustomobject]@{running=$true;pid=$process.Id;report=$record.report;log=$record.log}|ConvertTo-Json
        return
    }
    if(!(Test-Path -LiteralPath $record.report)){throw ('Review exited without a report; inspect '+$record.log)}
    $report=Get-Content -LiteralPath $record.report -Raw | ConvertFrom-Json
    $before=@(Get-Content -LiteralPath (Join-Path $root 'ProtectedBefore.json') -Raw | ConvertFrom-Json)
    $after=@(Get-ProtectedFiles)
    $unchanged=$before.Count -eq $after.Count
    foreach($file in $before){$current=@($after|Where-Object path -eq $file.path);if($current.Count -ne 1 -or $current[0].sha256 -ne $file.sha256 -or $current[0].bytes -ne $file.bytes){$unchanged=$false}}
    $summary=[pscustomobject]@{running=$false;passed=$report.passed;failures=$report.failures;protected_player_files_unchanged=$unchanged;protected_file_count=$before.Count;screenshots=$report.screenshots.Count;width=$report.width;height=$report.height;reading_scale=$report.reading_scale;report=$record.report;capture=$record.capture}
    $summary|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $root 'Summary.json')
    $summary|ConvertTo-Json -Depth 5
    if(!$unchanged -or $report.failures -gt 0){throw 'Settings review has failures; preserve the evidence and correct them before delivery.'}
    return
}

$editor=Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor.exe'
if(!(Test-Path -LiteralPath $editor -PathType Leaf)){throw 'The Development Editor executable is missing.'}
if(Test-Path -LiteralPath $root){throw 'Use a fresh review label to preserve earlier evidence.'}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
if(Get-CimInstance Win32_Process|Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
}){throw 'Another ProjectRogue editor or working build is running.'}
New-Item -ItemType Directory -Path $root -Force|Out-Null
$user=Join-Path $root 'User'
$log=Join-Path $root 'Run.log'
$capture=Join-Path $user ('Saved/Validation/SettingsMenu/'+$Label)
ConvertTo-Json -InputObject @(Get-ProtectedFiles) -Depth 5|Set-Content -LiteralPath (Join-Path $root 'ProtectedBefore.json')
$arguments=@(('"'+(Join-Path $project 'ProjectRogue.uproject')+'"'),'-game','-unattended','-nosound','-nosplash','-nop4',
    '-RogueSettingsMenuAudit','-RogueSettingsFixedCapture',('-RogueSettingsLabel='+$Label),('-RogueSettingsScale='+$TextScale),
    '-RenderOffscreen','-windowed','-ForceRes',('-ResX='+$Width),('-ResY='+$Height),
    ('"-UserDir='+$user+'"'),('"-abslog='+$log+'"'))
if(!$SharedDerivedData){$arguments+=('"-DDC=(InstalledEnginePak,Audit=(Type=FileSystem,Path='+(Join-Path $evidence 'DDC')+',ReadOnly=false))"')}
if($SoftwareRender){$arguments+=@('-d3d11','-AllowSoftwareRendering','-graphicsadapter=1')}
$process=Start-Process -FilePath $editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
$record=[pscustomobject]@{pid=$process.Id;started_utc=$process.StartTime.ToUniversalTime().ToString('o');label=$Label;user=$user;capture=$capture;report=(Join-Path $capture 'Report.json');log=$log;width=$Width;height=$Height;text_scale=$TextScale;software_render=$SoftwareRender.IsPresent;arguments=$arguments}
$record|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $recordPath
$record|ConvertTo-Json -Depth 5
