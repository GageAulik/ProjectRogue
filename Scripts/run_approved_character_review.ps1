param([Parameter(Mandatory=$true)][string]$Label)
$ErrorActionPreference='Stop'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a unique simple label.'}
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$root=Join-Path $project ('Saved/Validation/ApprovedCharacters/'+$Label)
if(Test-Path -LiteralPath $root){throw 'Choose a new label to preserve previous results.'}
$active=@(Get-Process -ErrorAction Stop|Where-Object {$_.ProcessName -match '^(UnrealEditor.*|ProjectRogue.*)$'})
if($active.Count){throw 'Another editor or game is running.'}
New-Item -ItemType Directory -Path $root | Out-Null
$protected=@()
foreach($saved in @((Join-Path $project 'Saved'),(Join-Path $project 'Packaged/Windows/ProjectRogue/Saved'))){
    foreach($relative in @('SaveGames','Reports','PlaytestReports','Telemetry')){
        $path=Join-Path $saved $relative
        if(Test-Path -LiteralPath $path){$protected+=@(Get-ChildItem -LiteralPath $path -File -Recurse)}
    }
    foreach($relative in @('Config/Windows/GameUserSettings.ini','Config/WindowsEditor/GameUserSettings.ini')){
        $path=Join-Path $saved $relative
        if(Test-Path -LiteralPath $path){$protected+=Get-Item -LiteralPath $path}
    }
}
$hashes=@($protected|Sort-Object FullName -Unique|ForEach-Object {[pscustomobject]@{path=$_.FullName;bytes=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}})
ConvertTo-Json -InputObject $hashes -Depth 4|Set-Content -LiteralPath (Join-Path $root 'ProtectedBefore.json')
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$arguments=@(('"'+(Join-Path $project 'ProjectRogue.uproject')+'"'),'-game','-RogueApprovedCharacterAudit','-RogueNativeAutomation',
    ('-RogueApprovedCharacterOutput="'+(Join-Path $root 'Renders')+'"'),'-RogueRunSeed=131071',
    '-unattended','-nosound','-nosplash','-RenderOffscreen','-windowed','-ForceRes','-ResX=1920','-ResY=1080',
    ('-UserDir="'+(Join-Path $root 'User')+'"'),('-abslog="'+(Join-Path $root 'Run.log')+'"'))
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{pid=$process.Id;root=$root;report=(Join-Path $root 'Renders/Report.json');log=(Join-Path $root 'Run.log');arguments=$arguments}
$record|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $root 'Process.json')
$record|ConvertTo-Json -Depth 4
