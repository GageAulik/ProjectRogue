param(
    [ValidateSet('Start','Collect','Encode')][string]$Action='Start',
    [Parameter(Mandatory=$true)][string]$EvidenceRoot,
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='Standard',
    [ValidateRange(1280,5120)][int]$Width=1920,
    [ValidateRange(720,2160)][int]$Height=1080,
    [ValidateSet('1','1.35')][string]$TextScale='1',
    [ValidateRange(12,120)][int]$FramesPerTreatment=60,
    [ValidateSet('D3D11','D3D12')][string]$RHI='D3D11',
    [switch]$Motion,
    [switch]$GPUProfile,
    [switch]$SoftwareRender,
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
    if(!(Test-Path -LiteralPath $record.report)){throw ('Lobby review exited without a report; inspect '+$record.log)}
    $report=Get-Content -LiteralPath $record.report -Raw | ConvertFrom-Json
    $before=@(Get-Content -LiteralPath (Join-Path $root 'ProtectedBefore.json') -Raw | ConvertFrom-Json)
    $after=@(Get-ProtectedFiles)
    $unchanged=$before.Count -eq $after.Count
    foreach($file in $before){$current=@($after|Where-Object path -eq $file.path);if($current.Count -ne 1 -or $current[0].sha256 -ne $file.sha256 -or $current[0].bytes -ne $file.bytes){$unchanged=$false}}
    $summary=[pscustomobject]@{running=$false;passed=$report.passed;failures=$report.failures;protected_player_files_unchanged=$unchanged;protected_file_count=$before.Count;frames=$report.frame_count;width=$report.width;height=$report.height;reading_scale=$report.reading_scale;gpu_adapter=$report.gpu_adapter;hardware_adapter=$report.hardware_adapter;hardware_timings_available=$report.gpu_profile.hardware_timings_available;report=$record.report;capture=$record.capture}
    $summary|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $root 'Summary.json')
    $summary|ConvertTo-Json -Depth 5
    if(!$unchanged -or $report.failures -gt 0){throw 'Lobby review has failures; preserve the evidence and correct them before delivery.'}
    return
}

if($Action -eq 'Encode'){
    $record=Get-Content -LiteralPath $recordPath -Raw | ConvertFrom-Json
    $summary=Get-Content -LiteralPath (Join-Path $root 'Summary.json') -Raw | ConvertFrom-Json
    $report=Get-Content -LiteralPath $record.report -Raw | ConvertFrom-Json
    if($summary.running -or $summary.failures -gt 0 -or !$summary.protected_player_files_unchanged -or $report.frame_count -lt 36 -or $report.capture_fps -ne 15){throw 'A completed passing motion review is required before encoding.'}
    $encoder=Join-Path $project '.tools/animation/imageio_ffmpeg/binaries/ffmpeg-win-x86_64-v7.1.exe'
    if(!(Test-Path -LiteralPath $encoder -PathType Leaf)){throw 'The project-local video encoder is unavailable.'}
    $manifest=@()
    foreach($treatment in @('Untreated','Subtle','Coarse')){
        $directory=Join-Path $record.capture ('Motion/'+$treatment)
        $frames=@(Get-ChildItem -LiteralPath $directory -Filter 'frame-????.png' -File|Sort-Object Name)
        if($frames.Count -ne $record.frames_per_treatment){throw ('The raw '+$treatment+' frame sequence is incomplete.')}
        for($index=0;$index -lt $frames.Count;$index++){if($frames[$index].Name -ne ('frame-{0:0000}.png' -f $index)){throw 'The raw frame sequence has a gap.'}}
        $video=Join-Path $root ('ChroniclesOfStyx-Lobby-'+$treatment+'.mp4')
        & $encoder -nostdin -n -v error -framerate 15 -i (Join-Path $directory 'frame-%04d.png') -frames:v $frames.Count -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart $video
        if($LASTEXITCODE -ne 0){throw 'Lobby-motion encoding failed.'}
        $manifest+=[pscustomobject]@{treatment=$treatment;video=$video;capture=$directory;frames=$frames.Count;fps=15;frames_are_unretouched=$true;clock='One normal fixed-step world tick per captured frame; animation phases begin later for each treatment';sha256=(Get-FileHash -LiteralPath $video -Algorithm SHA256).Hash}
    }
    $manifest|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $root 'Video.json')
    $manifest|ConvertTo-Json -Depth 5
    return
}

$editor=Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor.exe'
if(!(Test-Path -LiteralPath $editor -PathType Leaf)){throw 'The Development Editor executable is missing.'}
if($GPUProfile -and ($Motion -or $SoftwareRender)){throw 'GPUProfile is a separate hardware-only run without screenshot readbacks or fixed-clock motion.'}
if(Test-Path -LiteralPath $root){throw 'Use a fresh review label to preserve all earlier evidence.'}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
if(Get-CimInstance Win32_Process|Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
}){throw 'Another ProjectRogue editor or working build is running.'}
New-Item -ItemType Directory -Path $root -Force|Out-Null
$user=Join-Path $root 'User'
$log=Join-Path $root 'Run.log'
$capture=Join-Path $user ('Saved/Validation/Lobby/'+$Label)
ConvertTo-Json -InputObject @(Get-ProtectedFiles) -Depth 5|Set-Content -LiteralPath (Join-Path $root 'ProtectedBefore.json')
$arguments=@(('"'+(Join-Path $project 'ProjectRogue.uproject')+'"'),'-game','-unattended','-nosound','-nosplash','-nop4',
    '-RogueLobbyAudit',('-RogueLobbyLabel='+$Label),('-RogueLobbyScale='+$TextScale),('-RogueLobbyFrames='+$FramesPerTreatment),
    '-RenderOffscreen','-windowed','-ForceRes',('-ResX='+$Width),('-ResY='+$Height),('-'+$RHI.ToLowerInvariant()),
    ('"-UserDir='+$user+'"'),('"-abslog='+$log+'"'),
    ('"-DDC=(InstalledEnginePak,Audit=(Type=FileSystem,Path='+(Join-Path $evidence 'DDC')+',ReadOnly=false))"'))
if($Motion){$arguments+='-RogueLobbyMotion'}
if($GPUProfile){$arguments+='-RogueLobbyGPUProfile'}
if($SoftwareRender){$arguments+=@('-AllowSoftwareRendering','-graphicsadapter=1')}else{$arguments+='-graphicsadapter=0'}
$process=Start-Process -FilePath $editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
$record=[pscustomobject]@{pid=$process.Id;started_utc=$process.StartTime.ToUniversalTime().ToString('o');label=$Label;user=$user;capture=$capture;report=(Join-Path $capture 'Report.json');log=$log;width=$Width;height=$Height;text_scale=$TextScale;rhi=$RHI;motion=$Motion.IsPresent;gpu_profile=$GPUProfile.IsPresent;software_render=$SoftwareRender.IsPresent;frames_per_treatment=$FramesPerTreatment;arguments=$arguments}
$record|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $recordPath
$record|ConvertTo-Json -Depth 5
