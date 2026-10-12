param(
    [ValidateSet('Start','Collect','Encode')][string]$Action='Start',
    [string]$EvidenceRoot='Saved/Validation/LobbyRestart-20261008',
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='Reference01',
    [ValidateRange(1280,5120)][int]$Width=1920,
    [ValidateRange(720,2160)][int]$Height=1080,
    [ValidateSet('1','1.35')][string]$TextScale='1',
    [ValidateRange(12,2400)][int]$FramesPerTreatment=1200,
    [ValidateSet('D3D11','D3D12')][string]$RHI='D3D12',
    [switch]$Motion,
    [switch]$ViewsOnly,
    [switch]$AngleAudit,
    [switch]$Overview,
    [switch]$Blockout,
    [switch]$FlatFoundation,
    [switch]$DefaultShaderCache,
    [string]$PackagedPreviewRunId,
    [string]$EngineRoot='B:/Unreal Engine/UE_5.8'
)
$ErrorActionPreference='Stop'
$review=Join-Path $PSScriptRoot 'run_lobby_review.ps1'
& $review -Action $Action -EvidenceRoot $EvidenceRoot -Label $Label -Width $Width -Height $Height `
    -TextScale $TextScale -FramesPerTreatment $FramesPerTreatment -RHI $RHI -Motion:$Motion `
    -ViewsOnly:$ViewsOnly -AngleAudit:$AngleAudit -Overview:$Overview -Blockout:$Blockout -FlatFoundation:$FlatFoundation -DefaultShaderCache:$DefaultShaderCache -PackagedPreviewRunId $PackagedPreviewRunId -Restart -EngineRoot $EngineRoot
