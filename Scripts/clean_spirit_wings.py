"""Remove the generated neutral checkerboard, with explicit user authorization.

Preserves the first generated RGB sheet verbatim and all sixteen original cell
placements. Uses chromatic foreground connectivity rather than a rectangular
crop or a luminance key, retaining the dark bodies and pale green feather tips.
No engine, import, profile, or game process is started.
"""
from collections import deque
from pathlib import Path
import hashlib
import json
import shutil
import numpy as np
from PIL import Image, ImageFilter, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "ArtSource/ArtPreview"
SOURCE = ART / "SpiritWings-Generated.png"
TARGET = ART / "SpiritWings.png"
if not SOURCE.exists():
    shutil.copy2(TARGET, SOURCE)
original = Image.open(SOURCE).convert("RGB")
rgb = np.asarray(original).astype(np.float32)
height, width = rgb.shape[:2]
alpha = np.zeros((height, width), np.uint8)
frames = []
# Visually measured eye centers in the original source. The stable torso
# anchor sits 50px behind and 35px below the eye; changing wing silhouettes do
# not move this anchor or change pixels-per-world-unit in the renderer.
EYES = [(216,194),(509,188),(777,190),(1029,188),(1288,200),(1556,206),(1847,189),(2112,192),
        (217,523),(505,523),(771,525),(1022,527),(1284,533),(1557,544),(1844,533),(2096,531)]

def components(mask):
    seen = np.zeros(mask.shape, bool)
    retained = []
    for yy, xx in zip(*np.where(mask)):
        if seen[yy, xx]:
            continue
        points = []
        queue = deque([(int(yy), int(xx))]); seen[yy, xx] = True
        while queue:
            y, x = queue.popleft(); points.append((y, x))
            for ny, nx in ((y-1,x),(y+1,x),(y,x-1),(y,x+1)):
                if 0 <= ny < mask.shape[0] and 0 <= nx < mask.shape[1] and mask[ny,nx] and not seen[ny,nx]:
                    seen[ny,nx] = True; queue.append((ny,nx))
        if len(points) > 5000:
            retained.append(points)
    return retained

chroma = rgb.max(2)-rgb.min(2)
green = rgb[:,:,1]
candidate = ((chroma > 5) & (green > rgb[:,:,0]+1) & (green > rgb[:,:,2]+1)) | (rgb.mean(2)<150)
birds = components(candidate)
assert len(birds)==16, f"Expected 16 full silhouettes; found {len(birds)}"
birds.sort(key=lambda points:(min(y for y,x in points)>340,min(x for y,x in points)))
for index,points in enumerate(birds):
        row,column = divmod(index,8)
        ys,xs = zip(*points)
        # Extract by connected bird rather than equal-grid cells: several
        # generated feather tips cross the nominal 362px row boundary.
        x0,x1=max(0,min(xs)-3),min(width,max(xs)+4)
        y0,y1=max(0,min(ys)-3),min(height,max(ys)+4)
        cell = rgb[y0:y1,x0:x1]
        cell_chroma = chroma[y0:y1,x0:x1]
        mask=np.zeros((y1-y0,x1-x0),np.uint8)
        for yy,xx in points: mask[yy-y0,xx-x0]=255
        # Fill neutral eye/beak/highlight interiors but retain open feather gaps.
        exterior = Image.fromarray(255-mask).convert("L")
        ImageDraw.floodfill(exterior,(0,0),128,thresh=0)
        holes = np.asarray(exterior)==255
        filled = np.maximum(mask,holes.astype(np.uint8)*255)
        interior = np.asarray(Image.fromarray(filled).filter(ImageFilter.MinFilter(3)))>0
        edge_alpha = np.clip((cell_chroma-3)/12,0,1)*255
        a = np.where(interior,255,edge_alpha).astype(np.uint8)
        a[filled==0] = 0
        alpha[y0:y1,x0:x1] = a
        ys,xs = np.where(a>40)
        frames.append({"row":row,"frame":column,"sample_bounds":[x0,y0,x1,y1],
                       "eye_anchor":list(EYES[index]),"body_anchor":[EYES[index][0]-50,EYES[index][1]+35],
                       "visible_bounds":[int(x0+xs.min()),int(y0+ys.min()),int(x0+xs.max()+1),int(y0+ys.max()+1)],
                       "opaque_pixels":int((a==255).sum()),"partial_pixels":int(((a>0)&(a<255)).sum())})

# Remove neutral background contribution only on the recovered antialiased
# edge. Interior illustration pixels remain byte-identical to the source.
a = alpha.astype(np.float32)/255
edge = (a>0)&(a<1)
clean = rgb.copy()
clean[edge] = np.clip((rgb[edge]-235*(1-a[edge,None]))/a[edge,None],0,255)
clean[a==0] = 0
rgba = Image.fromarray(np.dstack((clean.astype(np.uint8),alpha)),"RGBA")
rgba.save(TARGET)
for name,color in (("Dark",(17,25,27,255)),("Light",(228,225,207,255))):
    background = Image.new("RGBA",rgba.size,color); background.alpha_composite(rgba)
    background.convert("RGB").save(ART/f"SpiritWings-QA-{name}.png")
report = {"source":SOURCE.name,"source_sha256":hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
          "output":TARGET.name,"output_sha256":hashlib.sha256(TARGET.read_bytes()).hexdigest(),
          "size":[width,height],"mode":"RGBA","transparent_pixels":int((alpha==0).sum()),
          "opaque_pixels":int((alpha==255).sum()),"partial_pixels":int(((alpha>0)&(alpha<255)).sum()),
          "method":"Connected jade/dark silhouette extraction, enclosed highlight retention, neutral edge unmatting; no resizing or cell repositioning",
          "frames":frames}
(ART/"SpiritWings-Cleanup.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
# A compact POD table makes the whole-sheet measurements available in cooked
# builds; there is no runtime source-file or JSON dependency.
rows=[]
for row in range(2):
    values=[]
    for f in frames[row*8:(row+1)*8]:
        x,y,x1,y1=f['sample_bounds'];px,py=f['body_anchor']
        values.append('        {'+','.join(f'{v}.f' for v in (x,y,x1-x,y1-y,px,py))+'}')
    rows.append('    {\n'+',\n'.join(values)+'\n    }')
table='// Generated by Scripts/clean_spirit_wings.py; original source remains unchanged.\nstatic constexpr FSpiritFrame SpiritFrames[2][8] =\n{\n'+',\n'.join(rows)+'\n};\n'
(ROOT/'Source/ProjectRogue/RogueSpiritFrames.inl').write_text(table,encoding='utf-8')
print(json.dumps({k:v for k,v in report.items() if k!="frames"},indent=2))
