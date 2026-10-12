from pathlib import Path
import runpy
import unreal
scripts=Path(unreal.Paths.project_dir()).resolve()/'Scripts'
runpy.run_path(str(scripts/'import_approved_lobby_art.py'),run_name='__main__')
runpy.run_path(str(scripts/'prepare_lobby_restart_map.py'),run_name='__main__')
unreal.log('APPROVED_LOBBY_NATIVE_ART_AND_LEVEL_READY')
