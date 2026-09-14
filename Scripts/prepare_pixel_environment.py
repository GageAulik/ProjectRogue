"""Pack image-tool-authored coarse artwork; do not modify the historical sources.

The user authorized local alpha cleanup and packing. This script only normalizes
newly reauthored imagery to its logical grid, removes generated matte, and preserves
the existing production atlas extents and anchor tables.
"""
from pathlib import Path
import hashlib, json, sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/'.tools/art'))
from PIL import Image
import numpy as np
from scipy import ndimage as ndi
ART=ROOT/'ArtSource/PixelOverhaul/Environment'
OUT=ART/'Prepared'; OUT.mkdir(exist_ok=True)

def digest(p): return hashlib.sha256(p.read_bytes()).hexdigest()

def remove_matte(im,connected_only=False,neutral_min=150):
    data=np.array(im.convert('RGBA')); rgb=data[:,:,:3].astype(np.int16)
    # New pixel sprites deliberately use chromatic tan highlights. The generated
    # white/gray checker is neutral; removing all of it also opens arch holes.
    neutral=(rgb.max(2)-rgb.min(2)<=30)&(rgb.min(2)>=neutral_min)
    if data[:,:,3].min()<128:
        alpha=data[:,:,3]>=128
    else:
        if connected_only:
            border=np.zeros(neutral.shape,bool);border[[0,-1],:]=neutral[[0,-1],:];border[:,[0,-1]]=neutral[:,[0,-1]]
            neutral=ndi.binary_propagation(border,mask=neutral)
        alpha=~neutral
    labels,_=ndi.label(alpha); sizes=np.bincount(labels.ravel())
    alpha &= sizes[labels]>=3
    data[:,:,3]=alpha.astype(np.uint8)*255
    data[~alpha,:3]=0
    return Image.fromarray(data)

def isolate(im,cols,rows,connected_only=False):
    im=remove_matte(im,connected_only); data=np.array(im); mask=data[:,:,3]>0
    labels,n=ndi.label(mask); sizes=np.bincount(labels.ravel())
    centers=[(im.width*(i%cols+.5)/cols,im.height*(i//cols+.5)/rows) for i in range(cols*rows)]
    assigned=np.full(n+1,-1,dtype=np.int32)
    for label,sl in enumerate(ndi.find_objects(labels),1):
        if sl is None or sizes[label]<3:continue
        y,x=sl; mid=((x.start+x.stop)*.5,(y.start+y.stop)*.5)
        assigned[label]=min(range(len(centers)),key=lambda i:(mid[0]-centers[i][0])**2+(mid[1]-centers[i][1])**2)
    result=[]
    for i in range(cols*rows):
        owned=assigned[labels]==i
        large=owned&(sizes[labels]>=120)
        assert large.any(),('No major sprite',i)
        owned &= ndi.distance_transform_edt(~large)<16
        yy,xx=np.where(owned); box=(int(xx.min()),int(yy.min()),int(xx.max()+1),int(yy.max()+1))
        cut=data.copy();cut[~owned]=0
        result.append((Image.fromarray(cut).crop(box),box))
    return result

def native(im,width,height,colors=20):
    im=im.resize((max(1,width),max(1,height)),Image.Resampling.NEAREST)
    data=np.array(im); alpha=data[:,:,3]>=128
    # Select distinct visible palette accents before mapping. Frequency-only
    # quantization otherwise spends most entries on near-identical robe/stone
    # shades and can erase a tiny gray face, amber eye or bronze gameplay symbol.
    values,counts=np.unique(data[:,:,:3][alpha],axis=0,return_counts=True)
    if len(values)>colors:
        samples=values.astype(np.float32);chosen=[int(np.argmax(counts))]
        distance=np.sum((samples-samples[chosen[0]])**2,axis=1)
        for _ in range(colors-1):
            index=int(np.argmax(distance));chosen.append(index)
            distance=np.minimum(distance,np.sum((samples-samples[index])**2,axis=1))
        palette=samples[chosen]
        mapping=np.argmin(np.sum((samples[:,None,:]-palette[None,:,:])**2,axis=2),axis=1)
        lookup={tuple(rgb):palette[mapping[i]].astype(np.uint8) for i,rgb in enumerate(values)}
        for y,x in zip(*np.where(alpha)):data[y,x,:3]=lookup[tuple(data[y,x,:3])]
    result=data;result[:,:,3]=alpha.astype(np.uint8)*255;result[~alpha,:3]=0
    return Image.fromarray(result)

def review(name,im):
    bg=Image.new('RGBA',im.size,(14,22,22,255));bg.alpha_composite(im)
    if max(bg.size)>1280:bg.thumbnail((1280,1280),Image.Resampling.NEAREST)
    bg.convert('RGB').save(OUT/f'{name}-Review.png')

def atlas(name,heights):
    source=ART/f'{name}-Generated.png'
    if not source.exists():return None
    historical=ROOT/'ArtSource/Environment'/f'{name}.png'
    original=Image.open(historical)
    metadata=json.loads((ROOT/'ArtSource/Environment/AssetMetadata.json').read_text())
    record=next(r for r in metadata if r['name']==name)
    sprites=isolate(Image.open(source),4,2 if name=='Stations' else 4)
    result=Image.new('RGBA',original.size); records=[]
    for i,((paint,box),region) in enumerate(zip(sprites,record['regions'])):
        x,y,w,h=region['pixels']; nh=heights[i]; nw=max(1,round(nh*w/h))
        # Fit uniformly and bottom-center within the unchanged UV region. Every
        # transparent margin is retained; no neighbor is sampled and no warp occurs.
        factor=min((nw-2)/paint.width,(nh-2)/paint.height)
        cut=native(paint,max(1,round(paint.width*factor)),max(1,round(paint.height*factor)))
        cell=Image.new('RGBA',(nw,nh));cell.paste(cut,((nw-cut.width)//2,nh-1-cut.height))
        expanded=cell.resize((w,h),Image.Resampling.NEAREST);result.paste(expanded,(x,y))
        records.append(dict(index=i,generated_bounds=box,production_pixels=[x,y,w,h],logical_cell=[nw,nh],uv=region['uv']))
    target=OUT/f'{name}.png';result.save(target);review(name,result)
    return dict(name=name,source=str(source.relative_to(ROOT)),source_sha256=digest(source),output=str(target.relative_to(ROOT)),sha256=digest(target),regions=records)

def singleton(name,historical,logical,opaque=False):
    source=ART/f'{name}-Generated.png'
    if not source.exists():return None
    im=Image.open(source).convert('RGBA')
    if not opaque:im=remove_matte(im)
    old=Image.open(ROOT/historical)
    if opaque:
        im=im.convert('RGB').resize((logical,logical),Image.Resampling.NEAREST)
        im=im.quantize(colors=20,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).convert('RGB')
    else:
        if name=='BlessingAltar':
            bounds=im.getbbox();paint=im.crop(bounds)
            region=json.loads((ROOT/'ArtSource/SanctuaryUpgrades/AssetMetadata.json').read_text())['region']
            x,y,w,h=[round(v*d) for v,d in zip(region[:4],[old.width,old.height,old.width,old.height])]
            nh=logical;nw=round(nh*w/h);factor=min((nw-2)/paint.width,(nh-2)/paint.height)
            cut=native(paint,round(paint.width*factor),round(paint.height*factor))
            cell=Image.new('RGBA',(nw,nh));cell.paste(cut,((nw-cut.width)//2,nh-1-cut.height))
            im=Image.new('RGBA',old.size);im.paste(cell.resize((w,h),Image.Resampling.NEAREST),(x,y))
        else:
            im=native(im,logical,round(logical*im.height/im.width))
            im=im.resize(old.size,Image.Resampling.NEAREST)
    target=OUT/f'{name}.png';im.save(target)
    if not opaque:review(name,im)
    return dict(name=name,source=str(source.relative_to(ROOT)),source_sha256=digest(source),output=str(target.relative_to(ROOT)),sha256=digest(target),logical_size=[logical,logical],production_size=list(im.size))

def ground_surfaces():
    source=ART/'GroundSurfaces-Generated.png'
    if not source.exists():return []
    sheet=Image.open(source).convert('RGB'); half=sheet.width//2; records=[]
    for name,x,y in [('Court',0,0),('Earth',1,0),('Riverbed',0,1),('Path',1,1)]:
        tile=sheet.crop((x*half,y*half,(x+1)*half,(y+1)*half)).resize((128,128),Image.Resampling.NEAREST)
        tile=tile.quantize(colors=20,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).convert('RGB')
        target=OUT/f'{name}.png';tile.save(target)
        records.append(dict(name=name,source=str(source.relative_to(ROOT)),source_sha256=digest(source),output=str(target.relative_to(ROOT)),sha256=digest(target),logical_size=[128,128],production_size=[128,128]))
    return records

def motion():
    source=ART/'EnvironmentMotion-Generated.png'
    if not source.exists():return None
    frames=isolate(Image.open(source),8,4,connected_only=True)
    result=Image.new('RGBA',(1774,887)); records=[]
    old_rects=[(46,11,176,212,204),(46,224,177,436,425),(46,448,176,649,646),(24,657,199,876,869)]
    for i,(paint,box) in enumerate(frames):
        row,col=divmod(i,8); left,top,right,bottom,foot=old_rects[row]
        left+=round(col*1774/8);right+=round(col*1774/8); w,h=right-left,bottom-top
        nh=28 if row<3 else 32;nw=round(nh*w/h)
        factor=min((nw-2)/paint.width,(nh-2)/paint.height)
        cut=native(paint,max(1,round(paint.width*factor)),max(1,round(paint.height*factor)),colors=16)
        cell=Image.new('RGBA',(nw,nh));cell.paste(cut,((nw-cut.width)//2,nh-1-cut.height))
        result.paste(cell.resize((w,h),Image.Resampling.NEAREST),(left,top))
        records.append(dict(row=row,frame=col,source_bounds=box,production_pixels=[left,top,w,h],logical_cell=[nw,nh],paint_sha256=hashlib.sha256(cut.tobytes()).hexdigest()))
    target=OUT/'EnvironmentMotion.png';result.save(target);review('EnvironmentMotion',result)
    return dict(name='EnvironmentMotion',source=str(source.relative_to(ROOT)),source_sha256=digest(source),output=str(target.relative_to(ROOT)),sha256=digest(target),frames=records)

def main():
    records=[]
    for name,heights in [('Architecture',[96,80,64,48,64,32,48,36,40,48,56,36,28,64,32,28]),('Nature',[80,80,80,40,40,28,36,32,48,40,48,48,48,48,28,40]),('Stations',[80,72,72,72,64,56,48,64])]:
        rec=atlas(name,heights)
        if rec:records.append(rec)
    for name,old,logical,opaque in [('Paving','ArtSource/Environment/Paving.png',128,True),('ObliqueArch','ArtSource/ArtPreview/ObliqueArch.png',128,False),('BlessingAltar','ArtSource/SanctuaryUpgrades/BlessingAltar.png',64,False)]:
        rec=singleton(name,old,logical,opaque)
        if rec:records.append(rec)
    records.extend(ground_surfaces())
    rec=motion()
    if rec:records.append(rec)
    (ART/'PreparedManifest.json').write_text(json.dumps(dict(method='Built-in image tool reauthoring, authorized matte cleanup, logical-grid normalization and anchor-preserving packing',assets=records),indent=2))
    print('Prepared',len(records),'environment sheets without changing historical sources or gameplay geometry.')

if __name__=='__main__':main()
