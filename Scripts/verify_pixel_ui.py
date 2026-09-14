"""Source-level provenance and UV containment checks for pixel UI replacement."""
from pathlib import Path
import hashlib,json
from PIL import Image,ImageDraw
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'ArtSource/PixelOverhaul/UI'
manifest=json.loads((ART/'ImportManifest.json').read_text(encoding='utf-8'))
records=manifest['textures'];checks=[]
def check(ok,message):checks.append({'passed':bool(ok),'message':message})
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
check(len(records)==31,'All 31 owned production and compatibility textures are staged')
check(len(set(r['asset'] for r in records))==len(records),'Stable asset paths are unique')
for r in records:
    for pathkey,hashkey in [('source','source_sha256'),('raw','raw_sha256'),('original','original_sha256')]:
        check(sha(ROOT/r[pathkey])==r[hashkey],r['name']+' '+pathkey+' hash is current')
    check((ROOT/r['prompt']).is_file(),r['name']+' preserves generation prompt')
    im=Image.open(ROOT/r['source'])
    check(im.mode=='RGBA' and im.size==(r['width'],r['height']),r['name']+' canvas and RGBA format match manifest')
    check(im.size==Image.open(ROOT/r['original']).size,r['name']+' preserves original canvas dimensions')

for name,rows in [('Ornaments',4),('RogueExpansion',4),('GodCards',2)]:
    if not (ART/(name+'.png')).exists():continue
    im=Image.open(ART/(name+'.png'));a=np.array(im)[:,:,3]
    for i in range(4*rows):
        x0,x1=round(i%4*im.width/4),round((i%4+1)*im.width/4)
        y0,y1=round(i//4*im.height/rows),round((i//4+1)*im.height/rows)
        cut=a[y0:y1,x0:x1]; yy,xx=np.where(cut>0)
        check(len(xx)>20,name+' cell '+str(i)+' contains its subject')
        if len(xx):check(xx.min()>0 and yy.min()>0 and xx.max()<cut.shape[1]-1 and yy.max()<cut.shape[0]-1,name+' cell '+str(i)+' retains a clear gutter')

for name,points in {'RefinementUI':[(157,200),(470,200),(784,200),(1097,200),(470,1100),(780,1110)],
    'TalentConnections':[(310,925)],'PackwardensBond':[(620,340)],'Ornaments':[(784,157),(1097,157),(157,470),(470,470),(784,400),(1097,1097)]}.items():
    a=np.array(Image.open(ART/(name+'.png')))
    for x,y in points:check(a[y,x,3]==0,name+' empty well has true alpha at '+str((x,y)))

neutral=next((r for r in records if r['name']=='BlessingNeutral'),None)
hover=next((r for r in records if r['name']=='BlessingHover'),None)
check(neutral and hover and neutral['source_sha256']==hover['source_sha256'],'Blessing focus shares exact frame pixels and geometry')
report={'passed':sum(c['passed'] for c in checks),'failed':sum(not c['passed'] for c in checks),'checks':checks,
    'scope':'Source hashes, canvas/alpha, UV cell gutters, empty wells and focus geometry. Runtime rendering is validated separately by root integration audits.'}
(ART/'Validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8')

# Preview contact sheet is not imported. It makes the overall palette and the
# large pixel clusters visible together, while original full-size proofs remain.
names=['WayfarerSymbols','StonePanel','BlessingNeutral','PowerIcons','PanIcons','RefinementUI','TalentWolf','EquipmentExpansion','EquipmentVariants','WolfRelics','RogueExpansion','PackwardensBond']
sheet=Image.new('RGB',(1600,1350),(13,22,23));draw=ImageDraw.Draw(sheet)
for i,name in enumerate(names):
    source=ART/(name+'.png')
    if not source.exists():continue
    im=Image.open(source);im.thumbnail((380,390),Image.Resampling.NEAREST)
    x=(i%4)*400+10;y=(i//4)*450+40
    sheet.paste(im,(x+(380-im.width)//2,y+(390-im.height)//2),im)
    draw.text((x,y-25),name,fill=(229,210,157))
sheet.save(ART/'UI-Contact-Review.png')
print(json.dumps({'passed':report['passed'],'failed':report['failed']}))
if report['failed']:raise SystemExit(1)
