param(
    [Parameter(Mandatory=$true)][string]$CaptureDirectory,
    [Parameter(Mandatory=$true)][ValidateSet('EmberFan','MoonScythe')][string]$Effect,
    [Parameter(Mandatory=$true)][string]$OutputDirectory
)
$ErrorActionPreference='Stop'
$encoder='B:/Rogue/ProjectRogue/.tools/animation/imageio_ffmpeg/binaries/ffmpeg-win-x86_64-v7.1.exe'
if(!(Test-Path -LiteralPath $encoder)){throw 'The project-local video encoder is required.'}
$capture=(Resolve-Path -LiteralPath $CaptureDirectory).Path
$report=Get-Content -LiteralPath (Join-Path $capture 'Report.json') -Raw | ConvertFrom-Json
if($report.failures -gt 0){throw 'Do not publish a preview from a failed capture audit.'}
$expected=if($report.capture_frame_count){[int]$report.capture_frame_count}elseif($Effect -eq 'EmberFan'){25}else{46}
$fps=if($report.capture_fps){[int]$report.capture_fps}else{30}
if($expected -lt 2 -or $fps -le 0){throw 'Capture timing metadata is invalid.'}
$frames=@(Get-ChildItem -LiteralPath $capture -Filter ($Effect+'-????.png') | Sort-Object Name)
if($frames.Count -ne $expected){throw 'Animation frame sequence is incomplete.'}
for($index=0;$index -lt $expected;$index++){
    if($frames[$index].Name -ne ('{0}-{1:0000}.png' -f $Effect,$index)){throw 'Animation frame numbers are not contiguous.'}
}
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$output=(Resolve-Path -LiteralPath $OutputDirectory).Path
$inputPattern=Join-Path $capture ($Effect+'-%04d.png')
$mp4=Join-Path $output ($Effect+'.mp4')
$gif=Join-Path $output ($Effect+'.gif')
# Preserve capture timing and hold the verified empty final scene until the
# recorded cast cooldown. Older Ember captures use their known base cooldown.
$cooldown=if($report.loop_cooldown_seconds){[double]$report.loop_cooldown_seconds}elseif($Effect -eq 'EmberFan'){3.8}else{2.8}
$duration=[Math]::Max($cooldown,$expected/[double]$fps)
$hold=($duration-$expected/[double]$fps).ToString('0.000000',[Globalization.CultureInfo]::InvariantCulture)
& $encoder -nostdin -n -v error -framerate $fps -i $inputPattern -vf ('tpad=stop_mode=clone:stop_duration='+$hold) -c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart $mp4
if($LASTEXITCODE -ne 0){throw 'MP4 encoding failed.'}
# The GIF is a closer view of the same unretouched game frames. Pixel art uses
# nearest-neighbor resizing; the full 1920x1080 recording is retained in MP4.
$filter='crop=1280:640:600:220,scale=960:480:flags=neighbor,tpad=stop_mode=clone:stop_duration='+$hold+',split[a][b];[a]palettegen=stats_mode=diff[p];[b][p]paletteuse=dither=none'
& $encoder -nostdin -n -v error -framerate $fps -i $inputPattern -filter_complex $filter -loop 0 $gif
if($LASTEXITCODE -ne 0){throw 'GIF encoding failed.'}
[pscustomobject]@{Effect=$Effect;Capture=$capture;Frames=$expected;CaptureFPS=$fps;LoopSeconds=$duration;MP4=$mp4;GIF=$gif}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $output ($Effect+'-Preview.json'))
Write-Output $mp4
Write-Output $gif
