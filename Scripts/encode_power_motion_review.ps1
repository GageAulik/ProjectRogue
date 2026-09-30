param(
    [Parameter(Mandatory=$true)][string]$CaptureDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory
)
$ErrorActionPreference='Stop'
$encoder='B:/Rogue/ProjectRogue/.tools/animation/imageio_ffmpeg/binaries/ffmpeg-win-x86_64-v7.1.exe'
if(!(Test-Path -LiteralPath $encoder)){throw 'The project-local video encoder is required.'}
$capture=(Resolve-Path -LiteralPath $CaptureDirectory).Path
$report=Get-Content -LiteralPath (Join-Path $capture 'Report.json') -Raw | ConvertFrom-Json
if($report.failures -gt 0){throw 'Do not publish previews from a failed motion audit.'}
$filter=[string]$report.selected_power
$expected=if(!$filter -and $report.clips.Count -in @(19,20)){$report.clips.Count}elseif(!$filter){20}elseif($filter -eq 'MoonScythe'){4}elseif($filter -in @('TidalWave','PestilentBloom','SearingBrand')){2}else{1}
if($report.clips.Count -ne $expected -or $report.capture_fps -ne 15){throw 'Unexpected motion review manifest.'}
if($filter -and @($report.clips|Where-Object power -ne $filter).Count){throw 'Filtered review contains an unrelated power.'}
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$output=(Resolve-Path -LiteralPath $OutputDirectory).Path
$videos=@()
foreach($clip in $report.clips){
    if($clip.name -notmatch '^[A-Za-z0-9_-]+$' -or $clip.frames -lt 2 -or $clip.fps -ne 15){throw 'Invalid clip metadata.'}
    $frames=@(Get-ChildItem -LiteralPath $capture -Filter ($clip.name+'-????.png') | Sort-Object Name)
    if($frames.Count -ne $clip.frames){throw ('Incomplete frame sequence: '+$clip.name)}
    for($index=0;$index -lt $frames.Count;$index++){
        if($frames[$index].Name -ne ('{0}-{1:0000}.png' -f $clip.name,$index)){throw ('Noncontiguous frames: '+$clip.name)}
    }
    $mp4=Join-Path $output ($clip.name+'.mp4')
    & $encoder -nostdin -n -v error -framerate $clip.fps -i (Join-Path $capture ($clip.name+'-%04d.png')) -frames:v $clip.frames -c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart $mp4
    if($LASTEXITCODE -ne 0){throw ('MP4 encoding failed: '+$clip.name)}
    $videos+=[pscustomobject]@{Name=$clip.name;Power=$clip.power;Density=$clip.density;Frames=$clip.frames;FPS=$clip.fps;Video=$mp4}
}
$manifest=[pscustomobject]@{Capture=$capture;FramesAreUnretouched=$true;Videos=$videos}
$manifest|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $output 'Videos.json')
$manifest|ConvertTo-Json -Depth 4
