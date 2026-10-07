"""Preserve actual game-rendered destination captures and prepare coarse previews."""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
from PIL import Image

p=argparse.ArgumentParser()
p.add_argument('--source-dir',type=Path,required=True)
args=p.parse_args()
root=Path(__file__).resolve().parent.parent
out=root/'ArtSource/DestinationUI'
out.mkdir(parents=True,exist_ok=True)
entries=[]
for name in ('DestinationShores','DestinationDunes','DestinationCauseway'):
    source=args.source_dir/(name+'.png')
    original=out/(name+'-Source.png')
    if original.exists():raise RuntimeError('Original preview already exists: '+str(original))
    shutil.copy2(source,original)
    with Image.open(original) as im:
        assert im.width*9==im.height*16,(name,im.size)
        prepared=im.convert('RGB').resize((480,270),Image.Resampling.NEAREST).resize((1440,810),Image.Resampling.NEAREST)
        prepared.save(out/(name+'.png'))
    entries.append({'name':name,'original':original.relative_to(root).as_posix(),'original_sha256':hashlib.sha256(original.read_bytes()).hexdigest(),
                    'source':(out/(name+'.png')).relative_to(root).as_posix(),'native_grid':[480,270],'presentation_size':[1440,810],
                    'asset':'/Game/Art/DestinationUI/T_'+name,'source_sha256':hashlib.sha256((out/(name+'.png')).read_bytes()).hexdigest()})
(out/'DestinationPreviewManifest.json').write_text(json.dumps({'provenance':'Actual production maps captured with gameplay actors and HUD hidden; normal camera and deterministic seed. No third-party art.', 'textures':entries},indent=2)+'\n')
print(json.dumps({'prepared':len(entries),'manifest':str(out/'DestinationPreviewManifest.json')}))
