"""Pack reauthored legacy world sprite fallbacks at unchanged UV footprints."""
from pathlib import Path
import hashlib,json
from prepare_pixel_environment import ROOT,OUT,native,isolate,remove_matte,review,digest,Image,np
ART=ROOT/'ArtSource/PixelOverhaul/Environment/LegacyWorld'

def opaque_bounds(im):
    a=np.array(im.convert('RGBA'))[:,:,3]>=128
    yy,xx=np.where(a);return (int(xx.min()),int(yy.min()),int(xx.max()+1),int(yy.max()+1))

def fit(paint,rect,logical_height):
    x0,y0,x1,y1=rect;w,h=x1-x0,y1-y0
    nh=logical_height;nw=max(3,round(nh*w/h))
    factor=min((nw-2)/paint.width,(nh-2)/paint.height)
    cut=native(paint,max(1,round(paint.width*factor)),max(1,round(paint.height*factor)),colors=20)
    cell=Image.new('RGBA',(nw,nh));cell.paste(cut,((nw-cut.width)//2,nh-1-cut.height))
    return cell.resize((w,h),Image.Resampling.NEAREST)

records=[]
source=ART/'RogueAtlas-Generated.png';old=Image.open(ROOT/'ArtSource/RogueAtlas.png').convert('RGBA')
sprites=isolate(Image.open(source),4,4,connected_only=True);result=Image.new('RGBA',old.size);cells=[]
for i,(paint,box) in enumerate(sprites):
    row,col=divmod(i,4)
    x0,y0,x1,y1=[round(v) for v in (col*old.width/4,row*old.height/4,(col+1)*old.width/4,(row+1)*old.height/4)]
    oldcell=old.crop((x0,y0,x1,y1));b=opaque_bounds(oldcell)
    dest=(x0+b[0],y0+b[1],x0+b[2],y0+b[3]);nh=32 if i<6 else 48 if i in (6,7,12) else 32
    if i==14:nh=20
    cut=fit(paint,dest,nh);result.paste(cut,dest[:2]);cells.append(dict(index=i,source_bounds=box,production_bounds=dest,logical_height=nh))
target=OUT/'RogueAtlas.png';result.save(target);review('RogueAtlas',result)
records.append(dict(name='RogueAtlas',source=str(source.relative_to(ROOT)),source_sha256=digest(source),output=str(target.relative_to(ROOT)),sha256=digest(target),cells=cells))
for name,nh in [('RogueMinotaur',56),('RogueOracle',40)]:
    source=ART/f'{name}-Generated.png';old=Image.open(ROOT/f'ArtSource/{name}.png').convert('RGBA');bounds=opaque_bounds(old)
    paint=remove_matte(Image.open(source),neutral_min=185);paint=paint.crop(paint.getbbox())
    result=Image.new('RGBA',old.size);result.paste(fit(paint,bounds,nh),bounds[:2])
    target=OUT/f'{name}.png';result.save(target);review(name,result)
    records.append(dict(name=name,source=str(source.relative_to(ROOT)),source_sha256=digest(source),output=str(target.relative_to(ROOT)),sha256=digest(target),production_bounds=bounds,logical_height=nh))
(ART/'PreparedManifest.json').write_text(json.dumps(dict(method='Image tool reauthoring, connected matte cleanup and exact legacy UV footprint packing',assets=records),indent=2))
print('Prepared three complete legacy world sheets at unchanged atlas UV/foot extents.')
