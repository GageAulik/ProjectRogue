param([string]$Label='ForgeScrollRender01',[switch]$Motion,[string]$Executable='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe',[switch]$Packaged,[int]$Width=1920,[int]$Height=1080)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a unique simple label.'}
if(!(Test-Path -LiteralPath $Executable)){throw 'Requested executable does not exist.'}
$kind=if($Motion){'PowerScrollMotion'}else{'ForgeSalvage'}
$validation=$project+'/Saved/Validation/'+$kind
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/'+$kind+'-'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@()
if(!$Packaged){$arguments+=('"'+$project+'/ProjectRogue.uproject"')}
$arguments+=@('-game',('-Rogue'+$kind+'Audit'),('-Rogue'+$kind+'Label='+$Label),'-RogueNativeAutomation','-RogueRunSeed=131071','-unattended','-nosound','-windowed','-ForceRes',('-ResX='+$Width),('-ResY='+$Height),('-UserDir='+$userDir),('-abslog='+$log))
$process=Start-Process -FilePath $Executable -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;UserDir=$userDir;Log=$log;Executable=$Executable;Packaged=[bool]$Packaged;Report=$userDir+'/Saved/Validation/'+$kind+'/'+$Label+'/Report.json'}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
