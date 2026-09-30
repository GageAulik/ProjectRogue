"""Import effect and icon materials in one unattended editor session."""
from pathlib import Path
import runpy, unreal
scripts=Path(unreal.Paths.project_dir()).resolve()/'Scripts'
for name in ('import_spell_effects.py','import_power_icon_sampling.py'):
    runpy.run_path(str(scripts/name),run_name='__main__')
unreal.log('SPELL CLEANUP IMPORTS COMPLETE')
