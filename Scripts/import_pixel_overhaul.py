"""Coordinated production import. Originals are backed up before first use."""
from pathlib import Path
import json, re, runpy, shutil, unreal

root=Path(unreal.Paths.project_dir()).resolve()
backup=root/'Saved/PixelOverhaulBackup/Content/Art'
if not backup.exists():
    shutil.copytree(root/'Content/Art',backup)
command=unreal.SystemLibrary.get_command_line()
requested=re.search(r'-RoguePixelTracks=([^\s]+)',command)
tracks=requested.group(1).split(',') if requested else ['environment','cast','ui','effects','pickups']
assert all(t in ('environment','environment_materials','cast','ui','effects','pickups') for t in tracks)
for track in tracks:
    unreal.log('PIXEL OVERHAUL IMPORT START '+track)
    runpy.run_path(str(root/f'Scripts/import_pixel_{track}.py'),run_name='__main__')
unreal.log('PIXEL OVERHAUL IMPORT COMPLETE')
if '-RoguePixelVerify' in command:
    runpy.run_path(str(root/'Scripts/validate_pixel_overhaul.py'),run_name='__main__')
