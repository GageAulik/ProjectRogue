"""Clean the generated single XP crystal and pack the unchanged runtime UV."""
from pathlib import Path
import hashlib,json
import numpy as np
from PIL import Image
root=Path(__file__).resolve().parents[1]
folder=root/'ArtSource/PixelOverhaul/Pickups'
raw=folder/'ExperienceCrystal-Generated.png'
sprite=Image.open(raw).convert('RGBA');a=np.array(sprite)
rgb=a[:,:,:3].astype(np.int16)
key=(rgb[:,:,0]-rgb[:,:,1]>8)&(rgb[:,:,2]-rgb[:,:,1]>8)
a[key]=0
sprite=Image.fromarray(a);sprite=sprite.crop(sprite.getbbox())
canvas=Image.new('RGBA',(1536,1024))
# All five historical atlas slots receive the same new silhouette. Production
# samples only the established first rectangle and colors it by XP tier.
rects=[(48,316,209,703),(290,316,451,703),(657,316,818,703),
       (969,316,1130,703),(1294,316,1455,703)]
for x0,y0,x1,y1 in rects:
    scale=min((x1-x0-4)/sprite.width,(y1-y0-4)/sprite.height)
    packed=sprite.resize((round(sprite.width*scale),round(sprite.height*scale)),Image.Resampling.NEAREST)
    canvas.alpha_composite(packed,(x0+(x1-x0-packed.width)//2,y0+(y1-y0-packed.height)//2))
out=folder/'ExperienceCrystals.png';canvas.save(out)
bg=Image.new('RGBA',canvas.size,(12,19,20,255));bg.alpha_composite(canvas);bg.convert('RGB').save(folder/'ExperienceCrystals-Review.png')
entry=dict(asset='/Game/Art/Pursuit/T_ExperienceCrystals',source=str(out.relative_to(root)),
           sha256=hashlib.sha256(out.read_bytes()).hexdigest(),raw_sha256=hashlib.sha256(raw.read_bytes()).hexdigest(),
           size=list(canvas.size),production_rect=list(rects[0]),shared_shape=True,unchanged_world_height=35)
(folder/'Manifest.json').write_text(json.dumps(entry,indent=2))
print('XP crystal prepared: same source rectangle, size and runtime tier colors.')
