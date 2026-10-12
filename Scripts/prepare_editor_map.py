"""Refresh the approved v6 editor scene, preserving existing prop transforms."""
from pathlib import Path
import runpy
import unreal

script = Path(unreal.Paths.project_dir()).resolve() / "Scripts/import_asymmetric_lobby.py"
runpy.run_path(str(script), run_name="__main__")
unreal.log("PROJECTROGUE_EDITOR_MAP_READY /Game/Maps/LobbyRestart")
