param(
    [ValidateSet('Native','Visual')][string]$Mode='Native',
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='Native01',
    [ValidatePattern('^[A-Za-z0-9_.+]+$')][string]$Filters='ProjectRogue.Causeway+ProjectRogue.Experience',
    [ValidateSet(1600,1920)][int]$Width=1600,
    [switch]$AllowNativeValidationConcurrent,
    [switch]$RefinementOnly,
    [switch]$IdolOnly
)
$ErrorActionPreference='Stop'
$project=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path.Replace('\','/')
$root=$project+'/Saved/Validation/MourningCauseway/Runs/'+$Label
if(Test-Path -LiteralPath $root){throw 'Choose a new label to preserve previous evidence.'}
if(Get-CimInstance Win32_Process | Where-Object {
    $_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue' -and
    !($Mode -eq 'Visual' -and $AllowNativeValidationConcurrent -and $_.CommandLine -match '\-NullRHI' -and
        $_.CommandLine -match '\-UserDir=B:/Rogue/ProjectRogue/Saved/Validation/MourningCauseway/Runs/')
}){throw 'Another ProjectRogue editor is running. Preserve it and wait.'}
New-Item -ItemType Directory -Force -Path $root | Out-Null
$editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$cache=$project+'/Saved/Validation/MourningCauseway/DDC'
$arguments=@(('"'+$project+'/ProjectRogue.uproject"'),'-unattended','-nosound','-nosplash','-nop4',
    ('-DDC=(InstalledEnginePak,Audit=(Type=FileSystem,Path='+$cache+',ReadOnly=false))'),
    ('-UserDir='+$root+'/User'),('-abslog='+$root+'/Run.log'))
if($Mode -eq 'Native'){
    $arguments+=@('-NullRHI',('-ExecCmds="Automation RunTests '+$Filters+'"'),
        '-TestExit="Automation Test Queue Empty"',('-ReportExportPath='+$root+'/Report'))
    $report=$root+'/Report/index.json'
}else{
    $editor='B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
    $height=if($Width -eq 1600){900}else{1080}
    $arguments+=@('-game','-RogueCausewayVisualAudit',('-CausewayLabel='+$Label),'-RogueRunSeed=131071',
        '-RenderOffscreen','-windowed','-ForceRes',('-ResX='+$Width),('-ResY='+$height))
    if($RefinementOnly){$arguments+='-CausewayRefinementOnly'}
    if($IdolOnly){$arguments+='-CausewayIdolOnly'}
    $report=$root+'/User/Saved/Validation/MourningCauseway/Visual/'+$Label+'/Report.json'
}
$process=Start-Process -FilePath $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Mode=$Mode;Label=$Label;Root=$root;Report=$report;Filters=$Filters;Started=(Get-Date).ToString('o')}
$record|ConvertTo-Json|Set-Content -LiteralPath ($root+'/Process.json')
$record|ConvertTo-Json
