"""Import the original external animation and UI artwork after a reflected C++ build."""
from pathlib import Path
import runpy
import unreal

root = Path(unreal.Paths.project_dir())
for script in ('build_animation_assets.py', 'build_ui_art.py'):
    runpy.run_path(str(root / 'Scripts' / script), run_name='__main__')
unreal.log('ROGUE ASCENSION ART IMPORT COMPLETE')
