param(
    [string]$Label='RenderFinal',
    [string]$Executable='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe',
    [switch]$Packaged
)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique render-test label.'}
if(!(Test-Path -LiteralPath $Executable)){throw 'The requested executable does not exist.'}
$validation=$project+'/Saved/Validation/Mastery'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/Mastery-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@()
if(!$Packaged){$arguments+=('"'+$project+'/ProjectRogue.uproject"')}
$arguments+=@('-game','-RogueQuestMasteryAudit',('-RogueQuestMasteryLabel='+$Label),'-unattended','-nosound','-windowed','-ForceRes','-ResX=2560','-ResY=1440',('-UserDir='+$userDir),('-abslog='+$log))
$process=Start-Process -FilePath $Executable -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;UserDir=$userDir;Log=$log;Executable=$Executable;Packaged=[bool]$Packaged}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
