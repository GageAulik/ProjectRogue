param([string]$Archive)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$friendRoot=[IO.Path]::GetFullPath((Join-Path $project 'Saved/FriendBuild'))
function Get-Preview([string]$Candidate){
    $path=[IO.Path]::GetFullPath($Candidate)
    if(!$path.StartsWith($friendRoot+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){return $null}
    if(Test-Path -LiteralPath $path -PathType Leaf){$path=[IO.Path]::GetDirectoryName($path)}
    if(Test-Path -LiteralPath (Join-Path $path 'Windows/ProjectRogue.exe')){$path=Join-Path $path 'Windows'}
    $marker=Join-Path $path 'LOBBY-RESTART-PREVIEW.json'
    if(!(Test-Path -LiteralPath $marker -PathType Leaf)){return $null}
    try{$identity=Get-Content -LiteralPath $marker -Raw|ConvertFrom-Json}catch{return $null}
    if($identity.status -ne 'succeeded' -or !$identity.working_copy_preview -or $identity.formal_release -or !$identity.source_inputs_unchanged){return $null}
    [pscustomobject]@{runtime=$path;identity=$identity}
}
try{
    if($Archive){
        $candidate=if([IO.Path]::IsPathRooted($Archive)){$Archive}
            elseif($Archive -match '^LobbyRestartPreview-[A-Za-z0-9._-]+$'){Join-Path $friendRoot ('Archive-'+$Archive)}
            else{Join-Path $friendRoot $Archive}
        $preview=Get-Preview $candidate
        if(!$preview){throw 'The selected archive is not a completed verified local lobby preview.'}
    }
    else{
        $previews=@(Get-ChildItem -LiteralPath $friendRoot -Directory -Filter 'Archive-LobbyRestartPreview-*' -ErrorAction SilentlyContinue|
            ForEach-Object{Get-Preview $_.FullName})
        $preview=$previews|Sort-Object {$_.identity.finished_utc} -Descending|Select-Object -First 1
        if(!$preview){throw 'No completed lobby preview is available yet.'}
    }
    $bootstrap=Join-Path $preview.runtime 'ProjectRogue.exe'
    $game=Join-Path $preview.runtime 'ProjectRogue/Binaries/Win64/ProjectRogue.exe'
    if(!(Test-Path -LiteralPath $bootstrap -PathType Leaf) -or !(Test-Path -LiteralPath $game -PathType Leaf) -or
        (Get-FileHash -LiteralPath $bootstrap -Algorithm SHA256).Hash.ToLowerInvariant() -ne $preview.identity.bootstrap_sha256 -or
        (Get-FileHash -LiteralPath $game -Algorithm SHA256).Hash.ToLowerInvariant() -ne $preview.identity.game_executable_sha256){
        throw 'The preview executable no longer matches its recorded build identity.'
    }
    Start-Process -FilePath $bootstrap -WorkingDirectory $preview.runtime -WindowStyle Normal -ArgumentList @('-windowed','-ResX=1920','-ResY=1080')
}
catch{Write-Host $_.Exception.Message;exit 1}
