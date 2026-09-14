[CmdletBinding()]
param(
    [switch]$Audit,
    [ValidatePattern('^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$')]
    [string]$Label = ('Preview-' + (Get-Date -Format 'yyyyMMdd-HHmmss')),
    [ValidateRange(800,3840)]
    [int]$ResX = 1600,
    [ValidateRange(600,2160)]
    [int]$ResY = 900
)

$ErrorActionPreference = 'Stop'
$previewProject = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\ProjectRogue.uproject'))
$previewDirectory = Split-Path -Parent $previewProject
$previewEditor = 'B:\Unreal Engine\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'

if (-not (Test-Path -LiteralPath $previewProject -PathType Leaf)) {
    throw "Project file not found: $previewProject"
}
if (-not (Test-Path -LiteralPath $previewEditor -PathType Leaf)) {
    throw "Unreal Engine 5.8 was not found at: $previewEditor"
}

# Use the current editor build, never an older friend package. This script
# does not build, copy profiles, change preferences, or modify the project.
$previewArguments = @(
    ('"' + $previewProject + '"'),
    '/Game/Maps/ShoresOfStyx',
    '-game',
    '-RogueArtPreview',
    '-windowed',
    '-ForceRes',
    '-WinX=80',
    '-WinY=80',
    "-ResX=$ResX",
    "-ResY=$ResY",
    '-nosplash',
    '-nop4'
)
if ($Audit) {
    $previewArguments += @('-RogueArtPreviewAudit', '-unattended', "-RogueArtPreviewLabel=$Label")
}

# The user-facing preview is deliberately visible. Interactive runs stay open;
# the opt-in audit performs its own bounded checks and then exits.
$previewProcess = Start-Process -FilePath $previewEditor -ArgumentList $previewArguments `
    -WorkingDirectory $previewDirectory -WindowStyle Normal -PassThru
Write-Output "Art preview opened (process $($previewProcess.Id))."
if ($Audit) {
    Write-Output ("Audit output: " + (Join-Path $previewDirectory "Saved\Validation\ArtPreview\$Label"))
}
