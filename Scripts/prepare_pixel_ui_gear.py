"""Measured UI gear packing and authorized border-connected matte cleanup."""
from pathlib import Path
import json
import numpy as np
from PIL import Image,ImageDraw
from prepare_pixel_ui import ROOT,ART,clean
from scipy import ndimage as ndi

SPECS={
 'WolfRelics':dict(original='Wayfarer/WolfRelics.png',neutral_min=174,neutral_spread=27,holes=[],cuts=[0,601,1254]),
 'EquipmentExpansion':dict(original='GearUI/EquipmentExpansion.png',neutral_min=174,neutral_spread=27,
     holes=[(164,773),(461,730),(796,747),(154,1105),(1110,972)],cuts=[0,325,620,888,1254]),
 'EquipmentInterface':dict(original='GearUI/EquipmentInterface.png',neutral_min=104,neutral_spread=27,
     holes=[(477,573),(171,1000),(479,913)],cuts=[0,420,780,1254]),
 'EquipmentVariants':dict(original='Refinement/EquipmentVariants.png',neutral_min=174,neutral_spread=27,
     holes=[(800,205),(1091,208),(180,1100),(872,1148),(108,1036),(210,1040),(176,1187),(142,1147)],cuts=[0,318,644,954,1254]),
}
gear=json.loads((ROOT/'ArtSource/GearUI/regions.json').read_text())

def run(name,spec):
    raw=ART/f'{name}-Generated.png'
    im,report=clean(raw,dict(spec,hole_canvas=(1254,1254)))
    original_size=Image.open(ROOT/'ArtSource'/spec['original']).size
    assert im.size==(1254,1254), (name,im.size)
    if name.startswith('Equipment') and name!='EquipmentVariants':
        entries=next(x for x in gear['atlases'] if x['name']==name)['entries']
        targets=[e['square_region_px'] for e in entries]
        columns=4
    elif name=='WolfRelics':
        targets=[[20,0,609,609],[663,5,591,591],[0,607,647,647],[621,615,633,633]];columns=2
    else:
        targets=[[round((i%4)*1254/4),round((i//4)*1254/4),round(1254/4),round(1254/4)] for i in range(16)];columns=4
    out=Image.new('RGBA',original_size);placements=[]
    data=np.array(im);labels,count=ndi.label(data[:,:,3]>0)
    parts=[np.zeros_like(data) for _ in targets]
    for label in range(1,count+1):
        yy,xx=np.where(labels==label)
        if len(xx)<20:continue
        row=min(len(spec['cuts'])-2,int(np.searchsorted(spec['cuts'],np.median(yy),side='right')-1))
        col=int(np.median(xx)//(1254/columns))
        if name=='WolfRelics':col=1 if np.median(xx)>700 else 0
        idx=row*columns+col
        if idx>=len(parts):continue
        parts[idx][yy,xx]=data[yy,xx]
    for i,target in enumerate(targets):
        row=i//columns;col=i%columns
        box=[round(col*1254/columns),spec['cuts'][row],round((col+1)*1254/columns),spec['cuts'][row+1]]
        part=Image.fromarray(parts[i])
        bbox=part.getbbox();assert bbox,(name,i)
        part=part.crop(bbox)
        tx,ty,tw,th=target
        scale=min((tw-12)/part.width,(th-12)/part.height)
        size=(max(1,round(part.width*scale)),max(1,round(part.height*scale)))
        part=part.resize(size,Image.Resampling.NEAREST)
        x=tx+(tw-size[0])//2;y=ty+(th-size[1])//2
        if name=='WolfRelics' and i==0:
            # Portrait centers the wolf's ears/face (x=447 on the raw canvas).
            # Let the far-left blade crop at the consumer boundary.
            x=round(tx+tw/2-(447-bbox[0])*scale)
            layer=Image.new('RGBA',(tw,th));layer.alpha_composite(part,(x-tx,y-ty))
            out.alpha_composite(layer,(tx,ty));x=tx;size=(tw,th);y=ty
        else:out.alpha_composite(part,(x,y))
        assert x>=tx and y>=ty and x+size[0]<=tx+tw and y+size[1]<=ty+th
        placements.append(dict(index=i,source_region=box,source_content=list(bbox),target_region=target,
                               packed_bounds=[x,y,x+size[0],y+size[1]],uniform_scale=scale))
    out.save(ART/f'{name}.png')
    report.update(regions=placements,all_content_inside_consumer_regions=True,packing='Individual measured regions; aspect preserved; nearest sampling; no old-art pixelation')
    (ART/f'{name}-Cleanup.json').write_text(json.dumps(report,indent=2))
    for suffix,color in [('Dark',(20,25,27,255)),('Light',(176,161,133,255))]:
        preview=Image.new('RGBA',out.size,color);preview.alpha_composite(out);preview.save(ART/f'{name}-Review-{suffix}.png')
    print(name,len(placements),'regions',report['removed_pixels'],'matte pixels removed')

if __name__=='__main__':
    for name,spec in SPECS.items():run(name,spec)
