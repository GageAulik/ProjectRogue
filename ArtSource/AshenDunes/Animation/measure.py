"""Read unchanged PNG alpha; emit measured fixed-canvas crop metadata. No image writes."""
from PIL import Image
from pathlib import Path
from array import array
import json, hashlib
ROOT=Path(__file__).parent
NAMES=['DuneHoplite','SandScorpion','EmberLamia','BronzeSentinel','SandboundShade','SpearCommander','ScorpionKing','OracleLamia','BronzeGuardian','Talos']
def clamp(v,lo,hi): return max(lo,min(hi,v))
result={'schema':1,'alphaThreshold':140,'sourcePolicy':'Original builtin image-generation PNGs unchanged. Python reads alpha only. Fixed crop canvas per sheet; measured boundaries supersede nominal grids.','sheets':[]}
for name in NAMES:
 p=ROOT/(name+'.png')
 if not p.exists(): continue
 im=Image.open(p).convert('RGBA'); w,h=im.size; cols=6 if name=='Talos' else 4; rows=4
 a=im.getchannel('A').point(lambda a:255 if a>140 else 0); pix=a.load()
 rowcounts=[sum(pix[x,y]>0 for x in range(w)) for y in range(h)]
 cutsY=[0]
 for n in range(1,rows):
  mid=round(h*n/rows);span=round(h/rows*.18)
  cutsY.append(min(range(mid-span,mid+span+1),key=lambda y:(rowcounts[y],abs(y-mid))))
 cutsY.append(h)
 bounds=[];regions=[]
 for r in range(rows):
  y0,y1=cutsY[r:r+2]; counts=[sum(pix[x,y]>0 for y in range(y0,y1)) for x in range(w)]
  cutsX=[0]
  for n in range(1,cols):
   mid=round(w*n/cols);span=round(w/cols*.18)
   cutsX.append(min(range(mid-span,mid+span+1),key=lambda x:(counts[x],abs(x-mid))))
  cutsX.append(w)
  for c in range(cols):
   x0,x1=cutsX[c:c+2]; local=a.crop((x0,y0,x1,y1)).getbbox()
   assert local, (name,r,c)
   b=[local[0]+x0,local[1]+y0,local[2]+x0,local[3]+y0];bounds.append(b);regions.append([x0,y0,x1,y1])
 cw=max(b[2]-b[0] for b in bounds)+4;ch=max(b[3]-b[1] for b in bounds)+4
 # Integral image for exact foreign-pixel/crop tests.
 table=[array('I',[0])*(w+1)]
 for y in range(h):
  line=array('I',[0]); total=0; prior=table[-1]
  for x in range(w):
   total+=pix[x,y]>0;line.append(total+prior[x+1])
  table.append(line)
 def count(box):
  x0,y0,x1,y1=box
  return table[y1][x1]-table[y0][x1]-table[y1][x0]+table[y0][x0]
 frames=[]
 for i,(b,region) in enumerate(zip(bounds,regions)):
  xmin=max(0,b[2]-cw+1);xmax=min(w-cw,b[0]-1);ymin=max(0,b[3]-ch+1);ymax=min(h-ch,b[1]-1)
  assert xmin<=xmax and ymin<=ymax,(name,i,b,cw,ch)
  ox=int(clamp(round((b[0]+b[2]-cw)/2),xmin,xmax));oy=int(clamp(round((b[1]+b[3]-ch)/2),ymin,ymax))
  expected=count(region)
  candidates=[(abs(x-ox)+abs(y-oy),x,y) for x in range(xmin,xmax+1) for y in range(ymin,ymax+1)]
  candidates.sort()
  chosen=None
  for _,x,y in candidates:
   if count([x,y,x+cw,y+ch])==expected:
    chosen=(x,y);break
  if chosen is None: chosen=(ox,oy)
  ox,oy=chosen
  # Semantic ground anchor: body/feet center, not full weapon bounds.
  cellw=w/cols; xbase=(i%cols)*cellw
  if name in ['DuneHoplite','SpearCommander']:
   fractions=[.56,.56,.55,.54,.55,.59,.66,.66,.57,.56,.60,.61,.59,.57,.60,.60]
  elif name in ['BronzeSentinel','BronzeGuardian']:
   fractions=[.54,.54,.54,.54,.55,.55,.65,.60,.54,.54,.55,.55,.54,.54,.55,.57]
  elif name in ['EmberLamia','OracleLamia']:
   fractions=[.55]*16
  elif name=='Talos':
   fractions=[.5]*24
  else: fractions=[.54]*16
  px=xbase+cellw*fractions[i]
  py=b[3]-1
  if 'Scorpion' in name: py-=h/rows*.09
  elif name=='SandboundShade': py-=h/rows*.05
  elif name in ['EmberLamia','OracleLamia']:py-=h/rows*.035
  else:py-=h/rows*.018
  if name=='DuneHoplite' and i==15:py-=h/rows*.09
  frames.append({'index':i,'nativeFacing':1 if name=='EmberLamia' and 4<=i<=8 else -1,'rect':[ox,oy,cw,ch],'alphaBounds':b,'clipRect':[b[0]-ox,b[1]-oy,b[2]-b[0],b[3]-b[1]],'pivot':[round(px-ox,2),round(py-oy,2)],'sourcePivot':[round(px,2),round(py,2)],'alphaPixels':expected,'foreignAlphaPixelsBeforeClip':count([ox,oy,ox+cw,oy+ch])-expected,'foreignAlphaPixelsAfterClip':count(b)-expected})
 standing=(sum(bounds[i][3]-bounds[i][1] for i in [0,1])/2)/ch
 result['sheets'].append({'name':name,'file':p.name,'width':w,'height':h,'columns':cols,'rows':rows,'nativeFacing':-1,'walkFrames':[0,3] if name=='BronzeGuardian' else [2,3],'budget':80 if name=='Talos' else 64 if NAMES.index(name)>=5 else 48,'canvas':[cw,ch],'standingFraction':round(standing,5),'sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'frames':frames})
 print(name,im.size,'canvas',cw,ch,'standing',round(standing,3),'frames',len(frames))
(ROOT/'Measurements.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
