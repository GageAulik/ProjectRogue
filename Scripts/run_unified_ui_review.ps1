param(
    [string]$Label='Review01',
    [switch]$DestinationArtOnly,
    [switch]$InteractiveMenusOnly,
    [switch]$MenuReworkReview,
    [switch]$CleanupReview,
    [switch]$PolishReview,
    [string]$Editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
)
$ErrorActionPreference='Stop'
$project=[System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique review label.'}
if((@($DestinationArtOnly.IsPresent,$InteractiveMenusOnly.IsPresent,$MenuReworkReview.IsPresent,$CleanupReview.IsPresent,$PolishReview.IsPresent) | Where-Object {$_}).Count -gt 1){throw 'Choose one capture mode.'}
if(!(Test-Path -LiteralPath $Editor)){throw 'Build the project editor before capturing production UI.'}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
if(Get-CimInstance Win32_Process | Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
}){throw 'Another ProjectRogue editor or working build is running.'}
$validation=Join-Path $project 'Saved/Validation/UnifiedUI'
$output=Join-Path $validation $Label
$userDir=Join-Path $validation ($Label+'User')
$log=Join-Path $project ('Saved/Logs/UnifiedUI-'+$Label+'.log')
if((Test-Path -LiteralPath $output) -or (Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous captures.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$protectedPaths=[System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach($rootPath in @((Join-Path $project 'Saved'),(Join-Path $project 'Packaged/Windows/ProjectRogue/Saved'),(Join-Path $userDir 'Saved'))){
    foreach($subdirectory in @('SaveGames','Reports','PlaytestReports')){
        $directoryPath=Join-Path $rootPath $subdirectory
        if(Test-Path -LiteralPath $directoryPath){Get-ChildItem -LiteralPath $directoryPath -File -Recurse | ForEach-Object {[void]$protectedPaths.Add($_.FullName)}}
    }
    foreach($relativePath in @('Config/Windows/GameUserSettings.ini','Config/WindowsEditor/GameUserSettings.ini')){
        $preferencePath=Join-Path $rootPath $relativePath
        if(Test-Path -LiteralPath $preferencePath){[void]$protectedPaths.Add([IO.Path]::GetFullPath($preferencePath))}
    }
}
$baselinePath=Join-Path $validation ($Label+'-ProtectedBefore.json')
$baseline=@(foreach($protectedPath in $protectedPaths){
    $protectedFile=Get-Item -LiteralPath $protectedPath
    [pscustomobject]@{Path=$protectedFile.FullName;Length=$protectedFile.Length;LastWriteTimeUtc=$protectedFile.LastWriteTimeUtc.ToString('o');SHA256=(Get-FileHash -LiteralPath $protectedPath -Algorithm SHA256).Hash}
})
$baseline | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $baselinePath
$arguments=@(
    ('"'+(Join-Path $project 'ProjectRogue.uproject')+'"'),'-game','-RogueUnifiedUIAudit',('-RogueUnifiedUILabel='+$Label),
    ('-RogueUnifiedUIOutput="'+$output+'"'),'-RogueRunSeed=736429',
    '-unattended','-nosound','-nosplash','-RenderOffscreen','-windowed','-ForceRes','-ResX=1920','-ResY=1080',
    ('-UserDir="'+$userDir+'"'),('-abslog="'+$log+'"')
)
if($DestinationArtOnly){$arguments+='-RogueDestinationArtOnly'}
if($InteractiveMenusOnly){$arguments+='-RogueInteractiveMenusOnly'}
if($MenuReworkReview){$arguments+='-RogueMenuReworkReview'}
if($CleanupReview){$arguments+='-RogueUICleanupReview'}
if($PolishReview){$arguments+='-RogueUIPolishReview'}
$process=Start-Process -FilePath $Editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;DestinationArtOnly=$DestinationArtOnly.IsPresent;InteractiveMenusOnly=$InteractiveMenusOnly.IsPresent;MenuReworkReview=$MenuReworkReview.IsPresent;CleanupReview=$CleanupReview.IsPresent;PolishReview=$PolishReview.IsPresent;Output=$output;Report=(Join-Path $output 'Report.json');ProtectedBefore=$baselinePath;UserDir=$userDir;Log=$log;Executable=$Editor}
$record | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $validation ($Label+'-Process.json'))
$record | ConvertTo-Json
