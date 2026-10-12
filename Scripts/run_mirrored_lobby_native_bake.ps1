param(
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='Bake01',
    [string]$EngineRoot='B:/Unreal Engine/UE_5.8'
)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$root=Join-Path $project ('Saved/Validation/MirroredRed-20261009/'+$Label)
if(Test-Path -LiteralPath $root){throw 'Choose a fresh bake label to preserve prior evidence.'}
$active=@(Get-Process -ErrorAction Stop|Where-Object {$_.ProcessName -match '^(UnrealEditor.*|ProjectRogue.*)$'})
if($active.Count){throw 'Another Unreal editor or ProjectRogue process is running.'}
$module=Join-Path $project 'Binaries/Win64/UnrealEditor-ProjectRogue.dll'
if(!(Test-Path -LiteralPath $module -PathType Leaf)){throw 'Compile the editor module first.'}
New-Item -ItemType Directory -Path $root|Out-Null
$user=Join-Path $root 'User'
$log=Join-Path $root 'Run.log'
$arguments=@(('"'+(Join-Path $project 'ProjectRogue.uproject')+'"'),
    '-game','-unattended','-nosound','-nosplash','-nop4','-RogueLobbyAudit',
    ('-RogueLobbyLabel='+$Label),'-RogueDimensionalNativeBake','-RenderOffscreen',
    '-windowed','-ForceRes','-ResX=1920','-ResY=1080','-d3d12',
    ('"-UserDir='+$user+'"'),('"-abslog='+$log+'"'),
    ('"-DDC=(InstalledEnginePak,Audit=(Type=FileSystem,Path='+$project.Replace('\','/')+'/Saved/Validation/MirroredRed-20261009/DDC,ReadOnly=false))"'))
$process=Start-Process -FilePath (Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor.exe') -ArgumentList $arguments -WindowStyle Hidden -PassThru
$record=[ordered]@{pid=$process.Id;started_utc=$process.StartTime.ToUniversalTime().ToString('o');root=$root;user=$user;log=$log;arguments=$arguments;module_sha256=(Get-FileHash -LiteralPath $module -Algorithm SHA256).Hash.ToLowerInvariant();scope='Fresh direct-native captures of all seven geometry families; pending visual and metadata review'}
$record|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $root 'Process.json')
$record|ConvertTo-Json -Depth 5
