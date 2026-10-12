param(
    [string]$EngineRoot='B:/Unreal Engine/UE_5.8',
    [ValidatePattern('^LobbyRestartPreview-[A-Za-z0-9][A-Za-z0-9._-]{0,79}$')]
    [string]$RunId=('LobbyRestartPreview-'+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')+'-'+[Guid]::NewGuid().ToString('N').Substring(0,8))
)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$friendRoot=[IO.Path]::GetFullPath((Join-Path $project 'Saved/FriendBuild'))
$stage=[IO.Path]::GetFullPath((Join-Path $friendRoot ('Stage-'+$RunId)))
$archive=[IO.Path]::GetFullPath((Join-Path $friendRoot ('Archive-'+$RunId)))
$evidence=[IO.Path]::GetFullPath((Join-Path $friendRoot ('Record-'+$RunId)))
$uat=Join-Path $EngineRoot 'Engine/Build/BatchFiles/RunUAT.bat'
if(!(Test-Path -LiteralPath $uat -PathType Leaf)){throw 'EngineRoot must contain RunUAT.bat.'}
foreach($target in @($stage,$archive,$evidence)){
    if(!$target.StartsWith($friendRoot+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){
        throw 'Every preview destination must remain below this project Saved/FriendBuild.'
    }
    if(Test-Path -LiteralPath $target){throw ('Preview destination already exists; choose a fresh RunId: '+$target)}
}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
try{
    $activeProjectProcesses=@(Get-CimInstance Win32_Process -ErrorAction Stop|Where-Object{
        ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
        ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
    })
}
catch{
    Write-Warning 'Process command lines are unavailable; using a conservative UnrealEditor/ProjectRogue process-name guard.'
    $activeProjectProcesses=@(Get-Process -ErrorAction Stop|Where-Object {$_.ProcessName -match '^(UnrealEditor.*|ProjectRogue.*)$'})
}
if($activeProjectProcesses.Count){throw 'Close the ProjectRogue editor or working game before packaging the preview.'}
if(!(Test-Path -LiteralPath (Join-Path $project 'Content/Maps/LobbyRestart.umap') -PathType Leaf)){
    throw 'Create and validate the fresh LobbyRestart map before packaging.'
}
if(!(Select-String -LiteralPath (Join-Path $project 'Config/DefaultEngine.ini') -Pattern '^GameDefaultMap=/Game/Maps/LobbyRestart\s*$' -Quiet)){
    throw 'This preview must start in the fresh LobbyRestart level.'
}

function Invoke-PreviewGit([string[]]$GitArguments){
    $value=@(& git -c ('safe.directory='+$project.Replace('\','/')) -C $project @GitArguments)
    if($LASTEXITCODE -ne 0){throw ('Git inventory failed: '+($GitArguments -join ' '))}
    return [string]::Join("`n",$value)
}
function Write-PreviewJson([string]$Path,$Value){
    [IO.File]::WriteAllText($Path,((ConvertTo-Json -InputObject $Value -Depth 10)+"`n"),[Text.UTF8Encoding]::new($false))
}
function Get-PreviewInputs{
    $names=(Invoke-PreviewGit -GitArguments @('ls-files','-z','--cached','--others','--exclude-standard')).Split([char]0)|Where-Object{$_}|Sort-Object -Unique
    $rows=[Collections.Generic.List[object]]::new()
    foreach($relative in $names){
        $path=[IO.Path]::GetFullPath((Join-Path $project $relative))
        if(!$path.StartsWith($project+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){
            throw ('Git input escapes the selected checkout: '+$relative)
        }
        $exists=Test-Path -LiteralPath $path -PathType Leaf
        if(!$exists -and (Test-Path -LiteralPath $path)){throw ('A directory/submodule needs a separate input inventory: '+$relative)}
        $rows.Add([pscustomobject]@{
            path=$relative.Replace('\','/');exists=$exists
            bytes=$(if($exists){(Get-Item -LiteralPath $path).Length}else{$null})
            sha256=$(if($exists){(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()}else{$null})
        })
    }
    $files=$rows.ToArray()
    $canonical=ConvertTo-Json -InputObject $files -Depth 5 -Compress
    $sha=[Security.Cryptography.SHA256]::Create()
    try{$digest=[BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($canonical))).Replace('-','').ToLowerInvariant()}
    finally{$sha.Dispose()}
    [pscustomobject]@{files=$files;digest=$digest}
}

# This is an explicitly local working-copy preview. Uncommitted intended source
# is captured honestly; no clean-commit or publication claim is made.
$before=Get-PreviewInputs
$commit=(Invoke-PreviewGit -GitArguments @('rev-parse','HEAD')).Trim()
$dirty=(Invoke-PreviewGit -GitArguments @('status','--porcelain=v1','--untracked-files=all')).Trim().Length -gt 0
foreach($target in @($stage,$archive,$evidence)){New-Item -ItemType Directory -Path $target|Out-Null}
$inputsPath=Join-Path $evidence 'InputsBefore.json'
$recordPath=Join-Path $evidence 'BuildRecord.json'
Write-PreviewJson $inputsPath $before.files
$arguments=@('BuildCookRun',('-project='+(Join-Path $project 'ProjectRogue.uproject')),
    '-platform=Win64','-clientconfig=Development','-build','-cook','-stage','-pak','-iostore','-archive','-prereqs',
    '-noP4','-unattended','-utf8output','-nocompileeditor','-ubtargs=-MaxParallelActions=1',
    ('-stagingdirectory='+$stage),('-archivedirectory='+$archive))
$record=[ordered]@{
    status='running';working_copy_preview=$true;formal_release=$false;configuration='Development'
    run_id=$RunId;source_commit=$commit;working_copy_dirty=$dirty;input_inventory_sha256=$before.digest
    input_count=$before.files.Count;inputs=$inputsPath;started_utc=[DateTime]::UtcNow.ToString('o')
    stage=$stage;archive=$archive;uat_executable=$uat;uat_arguments=$arguments
    uat_exit_code=$null;source_inputs_unchanged=$false;finished_utc=$null
}
Write-PreviewJson $recordPath $record
$exitCode=-1
try{
    & $uat @arguments 2>&1|Tee-Object -FilePath (Join-Path $evidence 'UAT.log')
    $exitCode=$LASTEXITCODE
}
finally{
    $record['uat_exit_code']=$exitCode
    $record['finished_utc']=[DateTime]::UtcNow.ToString('o')
    try{
        $after=Get-PreviewInputs
        Write-PreviewJson (Join-Path $evidence 'InputsAfter.json') $after.files
        $record['source_inputs_unchanged']=$before.digest -eq $after.digest
        $record['input_inventory_after_sha256']=$after.digest
    }
    catch{$record['verification_error']=$_.Exception.Message}
    $record['status']='failed'
    Write-PreviewJson $recordPath $record
}
if($exitCode -ne 0){throw ('Local preview build failed; retain its evidence: '+$recordPath)}
if(!$record['source_inputs_unchanged']){throw ('Build inputs changed while packaging; this archive is not verified: '+$recordPath)}
$runtime=Join-Path $archive 'Windows'
$bootstrap=Join-Path $runtime 'ProjectRogue.exe'
$game=Join-Path $runtime 'ProjectRogue/Binaries/Win64/ProjectRogue.exe'
if(!(Test-Path -LiteralPath $bootstrap -PathType Leaf) -or !(Test-Path -LiteralPath $game -PathType Leaf)){
    throw ('The fresh Development archive is incomplete: '+$runtime)
}
if(!(Get-ChildItem -LiteralPath (Join-Path $runtime 'ProjectRogue/Content/Paks') -Filter '*.ucas' -File -ErrorAction SilentlyContinue)){
    throw 'The local preview is missing cooked game content.'
}
$record['status']='succeeded'
$record['runtime_directory']=$runtime
$record['bootstrap_sha256']=(Get-FileHash -LiteralPath $bootstrap -Algorithm SHA256).Hash.ToLowerInvariant()
$record['game_executable_sha256']=(Get-FileHash -LiteralPath $game -Algorithm SHA256).Hash.ToLowerInvariant()
Write-PreviewJson $recordPath $record
Write-PreviewJson (Join-Path $runtime 'LOBBY-RESTART-PREVIEW.json') $record
Write-PreviewJson (Join-Path $runtime 'PREVIEW-SOURCE-INPUTS.json') $before.files
Write-Output ('Verified local working-copy preview: '+$runtime)
Write-Output ('Build identity: '+$recordPath)
