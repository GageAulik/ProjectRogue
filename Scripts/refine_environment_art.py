"""Reproduce the authorized perspective replacements and sprite edge cleanup.

Generated paint is isolated and uniformly packed, never skewed to fake a camera.
The retained Revision02 snapshots keep unchanged atlas cells byte-identical.
"""
from pathlib import Path
import hashlib, json, sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/'.tools/art'))
from PIL import Image
import numpy as np
from scipy import ndimage as ndi
from clean_environment_foliage import clean_cell

ART=ROOT/'ArtSource/Environment'; REV=ART/'Revision02'

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def isolate(path,cols,rows):
    im=Image.open(path).convert('RGBA'); data=np.asarray(im)
    rgb=data[:,:,:3].astype(np.int16)
    if data[:,:,3].min()<255:
        mask=data[:,:,3]>0
    else:
        # Reject the connected neutral generated matte, including open holes.
        candidate=(rgb.max(2)-rgb.min(2)<=18)&(rgb.min(2)>=170)
        border=np.zeros(candidate.shape,bool)
        border[[0,-1],:]=candidate[[0,-1],:]
        border[:,[0,-1]]=candidate[:,[0,-1]]
        background=ndi.binary_propagation(border,mask=candidate)
        # Framed openings enclose the generated checker matte. Remove its large
        # neutral islands too while retaining small enclosed stone highlights.
        matte_labels,_=ndi.label(candidate)
        matte_sizes=np.bincount(matte_labels.ravel())
        background |= candidate&(matte_sizes[matte_labels]>=80)
        mask=~background
    labels,n=ndi.label(mask); sizes=np.bincount(labels.ravel())
    centers=[(im.width*(i%cols+.5)/cols,im.height*(i//cols+.5)/rows) for i in range(cols*rows)]
    assignments=np.full(n+1,-1,np.int32)
    for ident,sl in enumerate(ndi.find_objects(labels),1):
        if sl is None or sizes[ident]<4:continue
        ys,xs=sl;x=(xs.start+xs.stop)*.5;y=(ys.start+ys.stop)*.5
        assignments[ident]=int(np.argmin([(x-cx)**2+(y-cy)**2 for cx,cy in centers]))
    result=[]
    for i in range(cols*rows):
        owned=assignments[labels]==i
        substantial=owned&(sizes[labels]>=160)
        owned &= ndi.distance_transform_edt(~substantial)<12
        yy,xx=np.where(owned)
        assert len(xx)>1800,(path.name,i,'Missing object')
        box=[max(0,int(xx.min())-4),max(0,int(yy.min())-4),min(im.width,int(xx.max())+5),min(im.height,int(yy.max())+5)]
        alpha=data[:,:,3].copy() if data[:,:,3].min()<255 else np.clip((ndi.distance_transform_edt(owned)-.25)*255,0,255).astype(np.uint8)
        alpha[~owned]=0
        rgba=np.dstack((data[:,:,:3],alpha))[box[1]:box[3],box[0]:box[2]].copy()
        # Clean background contamination before filtering and preserve padded RGB.
        rgba=clean_cell(rgba,darken_pale=False)[0]
        result.append((Image.fromarray(rgba),box))
    return result

def replace(atlas,record,index,paint,source,source_box):
    scale=min(1.,472/paint.width,468/paint.height)
    if scale<1:paint=paint.resize((round(paint.width*scale),round(paint.height*scale)),Image.Resampling.LANCZOS)
    x=index%4*512;y=index//4*512
    atlas.paste((0,0,0,0),(x,y,x+512,y+512))
    px=x+(512-paint.width)//2;py=y+488-paint.height
    atlas.paste(paint,(px,py))
    anchor=record['regions'][index]['anchor']
    record['regions'][index]=dict(index=index,source=str(source.relative_to(ART)),source_bounds=source_box,
        pixels=[px,py,paint.width,paint.height],anchor=anchor,
        uv=[px/atlas.width,py/atlas.height,paint.width/atlas.width,paint.height/atlas.height,*anchor])

def main():
    records=json.loads((REV/'AssetMetadata.json').read_text())
    byname={x['name']:x for x in records}
    atlases={name:Image.open(REV/f'{name}.png').convert('RGBA') for name in ('Architecture','Stations')}
    station=REV/'Stations-Perspective-Generated.png'
    architecture=REV/'Architecture-Perspective-Generated.png'
    guided=REV/'Geometry-Corrected-Generated.png'
    assert guided.exists(),'Await the geometry-guided final paint before importing'
    for index,(paint,box) in enumerate(isolate(station,4,2)):
        replace(atlases['Stations'],byname['Stations'],index,paint,station,box)
    for index,(paint,box) in zip((1,2,6,9,14,4,13,3),isolate(architecture,4,2)):
        replace(atlases['Architecture'],byname['Architecture'],index,paint,architecture,box)
    for (name,index),(paint,box) in zip((('Stations',0),('Stations',2),('Architecture',4),('Architecture',13)),isolate(guided,2,2)):
        replace(atlases[name],byname[name],index,paint,guided,box)
    for name,atlas in atlases.items():atlas.save(ART/f'{name}.png')
    # Direct file bytes retain RGB bleed in fully transparent texels.
    (ART/'Nature.png').write_bytes((REV/'Nature-Clean.png').read_bytes())
    sources=[station,architecture,guided,REV/'Nature-Clean.png']
    for name in ('Architecture','Stations','Nature'):
        record=byname[name];record['result_sha256']=sha(ART/f'{name}.png')
        record['revision']='Revision02 perspective and edge cleanup'
        canvas=Image.new('RGBA',Image.open(ART/f'{name}.png').size,(13,22,23,255))
        canvas.alpha_composite(Image.open(ART/f'{name}.png'));canvas.thumbnail((1280,1280))
        canvas.convert('RGB').save(REV/f'{name}-Final-Review.jpg',quality=97)
    (ART/'AssetMetadata.json').write_text(json.dumps(records,indent=2),encoding='utf-8')
    lines=['// Generated by Scripts/refine_environment_art.py; original paint aspect ratios retained.']
    for record in records:
        lines.append('static const double '+record['name']+'Regions[][6]={')
        for region in record['regions']:lines.append('    {'+','.join(f'{n:.9f}' for n in region['uv'])+'},')
        lines.append('};')
    (ROOT/'Source/ProjectRogue/RogueEnvironmentRegions.inl').write_text('\n'.join(lines)+'\n')
    manifest=dict(method='Built-in image generation, authorized local background cleanup and uniform padded packing; no perspective warping',
        sources=[dict(file=str(p.relative_to(ART)),sha256=sha(p)) for p in sources],
        unchanged_architecture_cells=[0,5,7,8,10,11,12,15],
        foliage_cleanup='Revision02/Nature-Edge-Cleanup.json')
    (REV/'RefinementManifest.json').write_text(json.dumps(manifest,indent=2))
    print('Packed 8 station and 8 architecture replacements; integrated selective foliage cleanup.')

if __name__=='__main__':main()
