"""Clean generated cast mattes and measure frames; originals stay preserved.

Uses the user's existing authorized local sprite-cleanup workflow. Re-authoring
is performed by imagegen, never by a source-art pixelation filter. This script
only removes the generated matte, isolates poses, and writes measured metadata.
"""
from pathlib import Path
import argparse
import ast
import hashlib
import json
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource/PixelOverhaul/Cast'
ANIM = json.loads((ROOT/'ArtSource/Animations/frame-measurements.json').read_text())
parsed=ast.parse((ROOT/'Scripts/measure_art_preview_characters.py').read_text())
fn=next(n for n in parsed.body if isinstance(n,ast.FunctionDef) and n.name=='components')
exec(compile(ast.Module(body=[fn],type_ignores=[]),'shared_alpha_components','exec'))
fn4=ast.parse(ast.unparse(fn).replace('def components(', 'def components4(').replace('x0 <= p1 and x1 >= p0','x0 < p1 and x1 > p0')).body[0]
exec(compile(ast.Module(body=[fn4],type_ignores=[]),'border_matte_components','exec'))

def original_metadata(name):
    if name == 'WolfMotion':
        return json.loads((ROOT/'ArtSource/Wayfarer/WolfFrameMeasurements.json').read_text())
    if name == 'AlphaWolf':
        return json.loads((ROOT/'ArtSource/Pan/AlphaWolfFrames.json').read_text())
    return ANIM[name]

def clean_matte(im):
    rgba = np.array(im.convert('RGBA'))
    rgb = rgba[:,:,:3].astype(np.int16)
    corner=rgb[0,0]
    if corner[1]>200 and corner[0]<60 and corner[2]<60:
        matte=(rgb[:,:,1]>150)&(rgb[:,:,1]>rgb[:,:,0]+70)&(rgb[:,:,1]>rgb[:,:,2]+70)
        rgba[matte]=0
        # Neutralize only chroma-key spill touching removed background. Teal
        # spirit interiors and authored neutral blade/fur colors remain intact.
        from PIL import ImageFilter
        near=np.array(Image.fromarray((matte*255).astype(np.uint8)).filter(ImageFilter.MaxFilter(3)))>0
        spill=near & ~matte & (rgb[:,:,1]>np.maximum(rgb[:,:,0],rgb[:,:,2])+25)
        rgba[:,:,1][spill]=np.maximum(rgba[:,:,0],rgba[:,:,2])[spill]
        return rgba,dict(removed_matte_pixels=int(matte.sum()),despilled_edge_pixels=int(spill.sum()),original_mode=im.mode,matte='imagegen chroma green')
    neutral = (rgb.max(2)-rgb.min(2) <= 18) & (rgb.min(2) >= 190)
    # The checkered matte is connected through square corners. Seed only the
    # image exterior; neutral sword interiors enclosed by outlines stay intact.
    matte=np.zeros(neutral.shape,bool)
    h,w=neutral.shape
    for spans in components4(neutral):
        if any(x0==0 or x1==w or y==0 or y==h-1 for x0,x1,y in spans):
            for x0,x1,y in spans:matte[y,x0:x1]=True
    rgba[matte] = 0
    # Source alpha is retained whenever the generator supplies actual alpha.
    opaque = rgba[:,:,3] > 0
    noise=0
    for spans in components(opaque):
        size=sum(x1-x0 for x0,x1,y in spans)
        if size<5:
            noise+=size
            for x0,x1,y in spans:rgba[y,x0:x1]=0
    return rgba, dict(removed_matte_pixels=int(matte.sum()), removed_speck_pixels=noise, original_mode=im.mode)

def prepare(name):
    source = ART / f'{name}-Matte.png'
    if (ART/f'{name}-Separated.png').exists():source=ART/f'{name}-Separated.png'
    if not source.exists():source=ART / f'{name}-Generated.png'
    old = original_metadata(name)
    image = Image.open(source)
    rgba, cleanup = clean_matte(image)
    if name=='SpiritBeast':
        # Purple spirits and gray boars have no authored chroma green. Remove
        # the darker green matte bridges in the narrow gaps between tusks and
        # neighboring hooves; these otherwise become false connected poses.
        rgb=np.array(image.convert('RGB')).astype(np.int16)
        key=(rgb[:,:,1]>rgb[:,:,0]+30)&(rgb[:,:,1]>rgb[:,:,2]+30)
        cleanup['removed_dark_chroma_bridge_pixels']=int(np.count_nonzero(key&(rgba[:,:,3]>0)))
        rgba[key]=0
    width,height = image.size
    columns,rows = old['grid']
    assert width/height > .3
    mask = rgba[:,:,3] > 16
    objects = components(mask)
    # Assign disconnected weapons/wisps by old measured silhouette and anchors,
    # then form an exact per-frame alpha mask. Measured clip planes exclude
    # neighbors even where an original pose crossed its nominal grid boundary.
    owner = np.full(mask.shape,-1,np.int16)
    source_scale = np.array([width/old['size'][0],height/old['size'][1]])
    bounds = [np.array(f['alpha_bounds'])*np.tile(source_scale,2) for f in old['frames']]
    for spans in objects:
        yy=np.concatenate([np.full(x1-x0,y) for x0,x1,y in spans])
        xx=np.concatenate([np.arange(x0,x1) for x0,x1,y in spans])
        # A few generated neighboring corpses touch at the nominal cell seam.
        # Partition only components wider than 1.6 cells; keep ordinary weapons
        # and disconnected magic wisps whole. Every source pixel is retained.
        if xx.max()-xx.min()>1.6*width/columns:
            if name=='SkeletonWarriorArcher' and yy.min()>height*.9:
                # The last two generated corpses touch at x=652 (887px source).
                # Use the measured contact seam, not the nominal x=665 cell
                # line that would assign one corpse's foot to its neighbor.
                assignments=np.where(xx<round(652*width/887),30,31)
            elif name=='SpiritBeast' and yy.min()>height*.85:
                # Measured nose/hoof contact seams of the three final boar
                # poses. Nominal grid seams intersect the neighboring feet.
                nose_hoof_seam=np.where(yy<round(1695*height/1774),round(441*width/887),round(433*width/887))
                assignments=np.where(xx<nose_hoof_seam,29,
                                     np.where(xx<round(656*width/887),30,31))
            else:
                assignments=np.minimum(rows-1,(yy*rows//height))*columns+np.minimum(columns-1,(xx*columns//width))
            owner[yy,xx]=assignments
            continue
        x,y = float(np.median(xx)),float(np.median(yy))
        def score(index):
            b=bounds[index]
            dx,dy=max(b[0]-x,0,x-b[2]),max(b[1]-y,0,y-b[3])
            return dx*dx+dy*dy+.002*((x-(b[0]+b[2])*.5)**2+(y-(b[1]+b[3])*.5)**2)
        chosen = min(range(len(bounds)),key=score)
        owner[yy,xx]=chosen
    if name=='SpiritBeast':
        # The hoof behind frame 29's tusk is part of frame 30. Its tiny exposed
        # piece is disconnected from 29 after the contact seam is partitioned.
        for spans in components(owner==29):
            if sum(x1-x0 for x0,x1,y in spans)<200:
                for x0,x1,y in spans:owner[y,x0:x1]=30
    # Double both texture dimensions AND the profile's scale grid. This keeps
    # Columns/texture_width and Rows/texture_height exactly unchanged, hence
    # every source pixel keeps its original world size. Explicit frame layouts
    # retain the original frame indices even though storage now has padding.
    target_width,target_height=old['size'][0]*2,old['size'][1]*2
    packed=np.zeros((target_height,target_width,4),np.uint8)
    packed_owner=np.full((target_height,target_width),-1,np.int16)
    shifts={}
    for f in old['frames']:
        index=f['index'];col=index%columns;row=index//columns
        dx=round((col*2+.5)*old['size'][0]/columns-col*width/columns)
        dy=round((row*2+.5)*old['size'][1]/rows-row*height/rows)
        yy,xx=np.where(owner==index)
        assert len(xx)>20, f'{name} missing frame {index}'
        packed[yy+dy,xx+dx]=rgba[yy,xx]
        packed_owner[yy+dy,xx+dx]=index
        shifts[index]=[dx,dy]
    rgba,owner=packed,packed_owner
    width,height=target_width,target_height
    mask=rgba[:,:,3]>16
    frames=[]
    Image.fromarray(rgba).save(ART/f'{name}-Cleanup-Diagnostic.png')
    for oldframe in old['frames']:
        index=oldframe['index']
        yy,xx=np.where(owner==index)
        assert len(xx)>20, f'{name} missing frame {index}'
        box=[int(xx.min()),int(yy.min()),int(xx.max()+1),int(yy.max()+1)]
        normals=np.c_[np.cos(np.linspace(0,2*np.pi,16,endpoint=False)),np.sin(np.linspace(0,2*np.pi,16,endpoint=False))]
        points=np.c_[xx+.5,yy+.5]/[width,height]
        supports=(points@normals.T).max(0)+.01/min(width,height)
        planes=[[float(n[0]),float(n[1]),float(s),1.] for n,s in zip(normals,supports)]
        rect=[max(0,box[0]-1),max(0,box[1]-1),min(width,box[2]+1),min(height,box[3]+1)]
        other=(owner>=0)&(owner!=index)
        bounded=np.zeros(mask.shape,bool)
        bounded[rect[1]:rect[3],rect[0]:rect[2]]=True
        fy,fx=np.where(other&bounded)
        foreign=np.c_[fx+.5,fy+.5]/[width,height]
        neighbors=int(np.count_nonzero((foreign@normals.T<=supports+1e-9).all(1)))
        if neighbors:
            print('Neighbor issue',name,index,neighbors,'bounds',box,'count',len(xx))
            diagnostic=np.zeros_like(rgba); diagnostic[owner==index]=rgba[owner==index]
            Image.fromarray(diagnostic).save(ART/f'{name}-Frame-{index}-Diagnostic.png')
        assert neighbors==0, f'{name}/{index} overlaps {neighbors} neighboring pixels'
        oldpivot=np.array(oldframe['pivot'])*source_scale+shifts[index]
        # Keep original grounded body x; update only the measured lower contact
        # edge so feet remain fixed through changed art height/pose silhouette.
        pivot=[float(oldpivot[0]),float(box[3])]
        frames.append(dict(index=index,alpha_bounds=box,rect=rect,pivot=pivot,
                           original_pivot=list(oldframe['pivot']),clip_planes=planes,
                           neighbor_pose_pixels_admitted=neighbors,alpha_pixels=int(len(xx))))
    result=ART/f'{name}.png'
    Image.fromarray(rgba).save(result)
    metadata=dict(source=result.name,raw_source=source.name,
                  sha256=hashlib.sha256(result.read_bytes()).hexdigest(),
                  raw_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                  size=[width,height],raw_size=list(image.size),grid=[columns*2,rows*2],pose_grid=[columns,rows],frames=frames,
                  original_size=old['size'],cleanup=cleanup,
                  processing='Imagegen matte cleanup; complete poses packed with 2x canvas and 2x profile scale grid, unchanged world pixel density; measured foot anchors')
    (ART/f'{name}-Frames.json').write_text(json.dumps(metadata,indent=2))
    for suffix,color in [('Dark',(20,25,27,255)),('Light',(176,161,133,255))]:
        preview=Image.new('RGBA',(width,height),color);preview.alpha_composite(Image.fromarray(rgba))
        preview.save(ART/f'{name}-Review-{suffix}.png')
    print(name,len(frames),'frames, zero neighbor pixels,',cleanup)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('names',nargs='+')
    args=parser.parse_args()
    for name in args.names:prepare(name)
