"""Import the complete scarcity presentation using unchanged source art."""
from pathlib import Path
import runpy

scripts = Path(__file__).resolve().parent
for name in ('import_scarcity_art.py', 'import_power_icon_sampling.py'):
    runpy.run_path(str(scripts / name), run_name='__main__')
