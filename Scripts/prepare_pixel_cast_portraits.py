"""Prepare generated portraits for the existing four measured UI regions.

Only authorized matte cleanup and atlas packing are performed here. Large
pixel clusters are authored by imagegen, not synthesized by a pixelation filter.
"""
import hashlib
import json
import numpy as np
from PIL import Image, ImageDraw
from prepare_pixel_cast import ART, clean_matte, components

source=ART/'CombatPortraits-Matte.png'
rgba,cleanup=clean_matte(Image.open(source))
regions=[(51,10,577,631),(663,97,1250,632),(39,656,599,1237),(609,660,1230,1227)]
names=['Hoplite','Hecate','Atalanta','StyxWolf']
objects=[]
for spans in components(rgba[:,:,3]>16):
    if sum(x1-x0 for x0,x1,y in spans)>1000:
        x0=min(x0 for x0,x1,y in spans);x1=max(x1 for x0,x1,y in spans)
        y0=min(y for x0,x1,y in spans);y1=max(y for x0,x1,y in spans)+1
        objects.append((spans,(x0,y0,x1,y1)))
assert len(objects)==4
objects.sort(key=lambda o:(o[1][1]>650,o[1][0]>627))
atlas=Image.new('RGBA',(1254,1254));records=[]
for name,(spans,bbox),region in zip(names,objects,regions):
    isolated=np.zeros_like(rgba)
    for x0,x1,y in spans:isolated[y,x0:x1]=rgba[y,x0:x1]
    sprite=Image.fromarray(isolated).crop(bbox)
    x0,y0,x1,y1=region
    scale=min(1.,(x1-x0-6)/sprite.width,(y1-y0-6)/sprite.height)
    size=(round(sprite.width*scale),round(sprite.height*scale))
    if size!=sprite.size:sprite=sprite.resize(size,Image.Resampling.NEAREST)
    x=x0+(x1-x0-sprite.width)//2;y=y1-sprite.height-3
    if name=='StyxWolf':
        # Keep the wolf's ears/head centered in the HUD's separate narrow crop.
        # The extended blade is deliberately not the centering reference.
        x=bbox[0]+50
    assert x>=x0 and x+sprite.width<=x1 and y>=y0 and y+sprite.height<=y1
    atlas.alpha_composite(sprite,(x,y))
    records.append(dict(id=name,source_bounds=list(bbox),ui_region=list(region),
                        packed_bounds=[x,y,x+sprite.width,y+sprite.height],scale=scale))
output=ART/'CombatPortraits.png';atlas.save(output)
proof=Image.new('RGBA',(1100,680),(20,25,27,255));draw=ImageDraw.Draw(proof)
for i,r in enumerate(regions):
    crop=atlas.crop(r);crop.thumbnail((250,330),Image.Resampling.NEAREST)
    proof.alpha_composite(crop,(i*270+10,35));draw.text((i*270+10,10),names[i],fill='white')
for x,bg in [(10,(20,25,27,255)),(360,(176,161,133,255))]:
    crop=atlas.crop((790,650,1235,1221));crop.thumbnail((215,280),Image.Resampling.NEAREST)
    card=Image.new('RGBA',(230,290),bg);card.alpha_composite(crop,((230-crop.width)//2,0))
    proof.alpha_composite(card,(x,380));draw.rectangle((x,380,x+230,670),outline=(191,143,60),width=3)
draw.text((620,400),'Keiana HUD crop: head centered; sword may crop.',fill='white')
proof.save(ART/'CombatPortraits-Review.png')
meta=dict(source=output.name,raw_source=source.name,size=list(atlas.size),
          sha256=hashlib.sha256(output.read_bytes()).hexdigest(),
          raw_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
          cleanup=cleanup,portraits=records,hud_wolf_region=[790,650,1235,1221])
(ART/'CombatPortraits-Regions.json').write_text(json.dumps(meta,indent=2))
print(json.dumps(meta,indent=2))
