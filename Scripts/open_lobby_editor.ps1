$ErrorActionPreference='Stop'
$projectRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$projectFile=Join-Path $projectRoot 'ProjectRogue.uproject'
$engineRoot='B:/Unreal Engine/UE_5.8'
$manifestPath=Join-Path $projectRoot 'Binaries/Win64/UnrealEditor.modules'

# Background fixes may be built into a separate DLL while the editor is open.
# On the user's next launch, restore a normal build so Live Coding stays usable.
if(Test-Path -LiteralPath $manifestPath){
    $manifest=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    if($manifest.Modules.ProjectRogue -match '^UnrealEditor-ProjectRogue-\d+\.dll$'){
        $editors=@(Get-Process -ErrorAction Stop | Where-Object {$_.ProcessName -match '^(UnrealEditor|ProjectRogue)'})
        if($editors.Count){throw 'Save and close Unreal Editor, then run Open-Lobby-Editor.bat again. No running editor was changed.'}
        $build=Join-Path $engineRoot 'Engine/Build/BatchFiles/Build.bat'
        & $build ProjectRogueEditor Win64 Development ("-Project="+$projectFile) -WaitMutex -NoHotReload -NoHotReloadFromIDE
        if($LASTEXITCODE -ne 0){throw 'The lobby editor build failed. The saved scene has not been changed.'}
        $manifest=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
        if($manifest.Modules.ProjectRogue -ne 'UnrealEditor-ProjectRogue.dll' -or
            !(Test-Path -LiteralPath (Join-Path $projectRoot 'Binaries/Win64/UnrealEditor-ProjectRogue.dll'))){
            throw 'The normal editor module was not restored. The editor was not launched.'
        }
    }
}
$editor=Join-Path $engineRoot 'Engine/Binaries/Win64/UnrealEditor.exe'
$script=Join-Path $PSScriptRoot 'open_asymmetric_lobby_editor.py'
# This launcher is explicitly run by the user to open an interactive editor.
Start-Process -FilePath $editor -ArgumentList @(('"'+$projectFile+'"'),('-ExecutePythonScript="'+$script+'"'),'-nosplash')
