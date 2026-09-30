param(
    [string]$Label='SpellEffects01',
    [string]$Executable='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe',
    [switch]$Packaged,
    [switch]$EmberAnimation,
    [switch]$MoonAnimation
)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a simple unique render-test label.'}
if(!(Test-Path -LiteralPath $Executable)){throw 'The requested executable does not exist.'}
if($EmberAnimation -and $MoonAnimation){throw 'Choose one animation capture mode per run.'}
$validation=$project+'/Saved/Validation/SpellEffects'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/SpellEffects-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@()
if(!$Packaged){$arguments+=('"'+$project+'/ProjectRogue.uproject"')}
$auditFlag=if($MoonAnimation){'-RogueMoonAnimationAudit'}elseif($EmberAnimation){'-RogueEmberAnimationAudit'}else{'-RogueSpellEffectsAudit'}
$arguments+=@('-game',$auditFlag,('-RogueSpellEffectsLabel='+$Label),'-RogueRunSeed=131071','-unattended','-nosound','-windowed','-ForceRes','-ResX=1920','-ResY=1080',('-UserDir='+$userDir),('-abslog='+$log))
$process=Start-Process -FilePath $Executable -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;UserDir=$userDir;Log=$log;Executable=$Executable;Packaged=[bool]$Packaged;EmberAnimation=[bool]$EmberAnimation;MoonAnimation=[bool]$MoonAnimation;CaptureFPS=if($EmberAnimation -or $MoonAnimation){30}else{0};Report=$userDir+'/Saved/Validation/SpellEffects/'+$Label+'/Report.json'}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
