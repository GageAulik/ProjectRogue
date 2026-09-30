param([string]$Label='RefinementPickups01',[int]$Width=1920,[int]$Height=1080,[string]$Executable='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe',[switch]$Packaged,[switch]$AllowIsolatedHeadless)
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if($Label -notmatch '^[A-Za-z0-9_-]+$'){throw 'Use a unique simple label.'}
if($Width -lt 1280 -or $Height -lt 720){throw 'Use a supported review resolution.'}
if(!(Test-Path -LiteralPath $Executable)){throw 'Requested executable does not exist.'}
$running=Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|ProjectRogue).*\.exe$' -and $_.CommandLine -match 'ProjectRogue'}
foreach($other in $running){
    $isolated=$other.CommandLine -match '-unattended' -and $other.CommandLine -match '-NullRHI' -and $other.CommandLine -match '-UserDir="?B:[/\\]Rogue[/\\]ProjectRogue[/\\]Saved[/\\]Validation[/\\]'
    if(!$AllowIsolatedHeadless -or !$isolated){throw 'Another ProjectRogue game/editor is running outside isolated headless validation.'}
}
$validation=$project+'/Saved/Validation/RefinementPickups'
$userDir=$validation+'/'+$Label+'User'
$log=$project+'/Saved/Logs/'+$Label+'.log'
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Choose a new label to preserve previous results.'}
New-Item -ItemType Directory -Force -Path $validation | Out-Null
$arguments=@()
if(!$Packaged){$arguments+=('"'+$project+'/ProjectRogue.uproject"')}
$arguments+=@('-game','-RogueRefinementPickupAudit',('-RogueRefinementPickupLabel='+$Label),'-RogueNativeAutomation','-RogueRunSeed=170218','-unattended','-nosound','-windowed','-ForceRes',('-ResX='+$Width),('-ResY='+$Height),('-UserDir='+$userDir),('-abslog='+$log))
$process=Start-Process -FilePath $Executable -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;UserDir=$userDir;Log=$log;Executable=$Executable;Packaged=[bool]$Packaged;Width=$Width;Height=$Height;Report=$userDir+'/Saved/Validation/RefinementPickups/'+$Label+'/Report.json'}
$record|ConvertTo-Json|Set-Content -LiteralPath ($validation+'/'+$Label+'-Process.json')
$record|ConvertTo-Json
