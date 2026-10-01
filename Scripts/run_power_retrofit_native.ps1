param([string]$Label='Native01',[string]$Filters='ProjectRogue.Divinity+ProjectRogue.Quests+ProjectRogue.PowerScrolls+ProjectRogue.PowerEvolution+ProjectRogue.Pan+ProjectRogue.Evolution.GroundPan+ProjectRogue.Combat.UncappedSummonPopulation+ProjectRogue.Combat.PassiveSummonsRequireInvestment+ProjectRogue.UI.WholeDamage')
$ErrorActionPreference='Stop'
$project='B:/Rogue/ProjectRogue'
if($Label -notmatch '^[A-Za-z0-9_-]+$' -or $Filters -notmatch '^[A-Za-z0-9_.+]+$'){throw 'Invalid test label or filters.'}
$workingBinaries=(Join-Path $project 'Binaries')+[IO.Path]::DirectorySeparatorChar
if(Get-CimInstance Win32_Process | Where-Object {
    ($_.Name -match '^UnrealEditor.*\.exe$' -and $_.CommandLine -match 'ProjectRogue') -or
    ($_.ExecutablePath -and $_.ExecutablePath.StartsWith($workingBinaries,[StringComparison]::OrdinalIgnoreCase))
}){throw 'Another ProjectRogue editor or working build is running.'}
$root=$project+'/Saved/Validation/PowerRetrofit/'+$Label
if(Test-Path -LiteralPath $root){throw 'Preserve prior results; choose a new label.'}
New-Item -ItemType Directory -Force -Path $root | Out-Null
$arguments=@(('"'+$project+'/ProjectRogue.uproject"'),'-unattended','-NullRHI','-nosound','-nosplash','-nop4',
 ('-UserDir='+$root+'/User'),('-abslog='+$root+'/Native.log'),('-ExecCmds="Automation RunTests '+$Filters+'"'),
 '-TestExit="Automation Test Queue Empty"',('-ReportExportPath='+$root+'/Report'))
$process=Start-Process -FilePath 'B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' -ArgumentList $arguments -PassThru -WindowStyle Hidden
$record=[pscustomobject]@{Pid=$process.Id;Label=$Label;Filters=$Filters;Root=$root}
$record|ConvertTo-Json|Set-Content -LiteralPath ($root+'/Process.json')
$record|ConvertTo-Json
