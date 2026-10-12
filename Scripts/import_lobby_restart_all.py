"""Serialize original art import and blank lobby map construction in one editor."""
from pathlib import Path
import runpy
import unreal

scripts=Path(unreal.Paths.project_dir()).resolve()/'Scripts'
runpy.run_path(str(scripts/'import_lobby_restart_art.py'),run_name='__main__')
runpy.run_path(str(scripts/'prepare_lobby_restart_map.py'),run_name='__main__')
unreal.log('LOBBY_RESTART_ART_AND_LEVEL_READY')
