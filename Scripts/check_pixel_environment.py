"""Read-only source/alpha/UV validation of the environment art track."""
from pathlib import Path
import json,hashlib,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/'.tools/art'))
from PIL import Image
import numpy as np
ART=ROOT/'ArtSource/PixelOverhaul/Environment';OUT=ART/'Prepared'
checks=[]
def check(ok,label):
    checks.append(dict(passed=bool(ok),check=label))
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
source=json.loads((ART/'SourceManifest.json').read_text(encoding='utf-8-sig'))
for record in source['sources']:
    p=ROOT/'ArtSource'/record['source'];check(digest(p)==record['sha256'],'Historical source unchanged: '+record['source'])
records=json.loads((ART/'PreparedManifest.json').read_text())['assets']
records+=json.loads((ART/'LegacyWorld/PreparedManifest.json').read_text())['assets']
check(len(records)==14,'All fourteen production/fallback texture outputs are recorded')
for record in records:
    name=record['name'];p=ROOT/record['output'];im=Image.open(p)
    check(digest(p)==record['sha256'],'Prepared hash matches manifest: '+name)
    check(p.parent==OUT,'Prepared file stays inside track output directory: '+name)
    if name in ('Paving','Court','Earth','Path','Riverbed'):
        check(im.mode=='RGB' and im.size==(128,128),'Opaque128px logical terrain tile: '+name)
        check(len(im.getcolors(1000000))<=20,'Terrain palette at most20colors: '+name)
    else:
        a=np.array(im.convert('RGBA'))[:,:,3]
        check(im.mode=='RGBA' and a.min()==0 and a.max()==255,'True nonempty transparent sprite image: '+name)
        check(set(np.unique(a)).issubset({0,255}),'Crisp binary alpha without pale blended fringe: '+name)
        check(np.all(np.array(im)[:,:,:3][a==0]==0),'Transparent RGB contains no matte bleed: '+name)
    for region in record.get('regions',[]):
        x,y,w,h=region['production_pixels'];a=np.array(im.crop((x,y,x+w,y+h)).convert('RGBA'))[:,:,3]
        check(a.any() and x>=0 and y>=0 and x+w<=im.width and y+h<=im.height,f'Nonempty region stays in atlas: {name}[{region["index"]}]')
motion=next(r for r in records if r['name']=='EnvironmentMotion')
check(len(motion['frames'])==32,'Environment animation retains all32frames')
for row in range(4):
    frames=[r for r in motion['frames'] if r['row']==row]
    check(len({r['paint_sha256'] for r in frames})==8,f'Environment row{row} has eight distinct motion frames')
report=dict(checks=checks,passed=sum(c['passed'] for c in checks),failed=sum(not c['passed'] for c in checks),scope='Source staging only. Runtime projection, depth, overlap and material compilation require root rendered validation.')
(ART/'Validation.json').write_text(json.dumps(report,indent=2))
print(report['passed'],'passed;',report['failed'],'failed')
assert report['failed']==0
