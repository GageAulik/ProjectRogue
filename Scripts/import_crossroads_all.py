from pathlib import Path
import runpy,unreal
scripts=Path(unreal.Paths.project_dir()).resolve()/'Scripts'
for filename in ['import_crossroads.py','import_rime_ward.py']:
 runpy.run_path(str(scripts/filename),run_name='__main__')
unreal.log('CROSSROADS ALL IMPORTS COMPLETE')
