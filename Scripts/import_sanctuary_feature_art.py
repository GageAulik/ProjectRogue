"""Run both authorized feature imports in one Unreal editor session."""
from pathlib import Path
import runpy, unreal
scripts=Path(unreal.Paths.project_dir()).resolve()/'Scripts'
runpy.run_path(str(scripts/'import_sanctuary_upgrades.py'),run_name='__main__')
runpy.run_path(str(scripts/'import_warning_material.py'),run_name='__main__')
unreal.log('SANCTUARY FEATURE ART COMPLETE')
