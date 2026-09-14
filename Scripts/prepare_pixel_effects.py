"""Clean generated effect mattes and retain production atlas geometry.

Artwork is re-authored by imagegen. This script only removes generated neutral
checker mattes, trims stray matte fragments and packs the new frames into the
existing measured UV envelopes. Originals and raw generations remain untouched.
"""
from pathlib import Path
import hashlib, json, re, sys, math
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'.tools/art'))
import numpy as np
from PIL import Image, ImageDraw, ImageOps
from scipy import ndimage as ndi

ROOT = Path(__file__).resolve().parents[1]
FOLDER = ROOT / 'ArtSource/PixelOverhaul/Effects'
SCHOOLS = ['Zeus','Ares','Demeter','Poseidon','Athena','Artemis','Hades','Hermes','Pan']
ENTRIES = [dict(name='VFX'+school,source=f'ArtSource/{"Pan" if school=="Pan" else "Refinement"}/VFX{school}.png',
               asset=f'/Game/Art/{"Pan" if school=="Pan" else "Refinement"}/T_VFX{school}',columns=8,rows=4) for school in SCHOOLS]
ENTRIES += [dict(name='SpiritWings',source='ArtSource/ArtPreview/SpiritWings.png',asset='/Game/Art/ArtPreview/T_SpiritWings',columns=8,rows=2),
            dict(name='CombatAccents',source='ArtSource/Pursuit/CombatAccents.png',asset='/Game/Art/Pursuit/T_CombatAccents',columns=2,rows=2),
            dict(name='WayfarerEffects',source='ArtSource/Wayfarer/WayfarerEffects.png',asset='/Game/Art/Wayfarer/T_WayfarerEffects',columns=4,rows=2),
            dict(name='EarthsplitterCracks',source='ArtSource/Unbound/EarthsplitterCracks.png',asset='/Game/Art/Unbound/T_EarthsplitterCracks',columns=2,rows=2)]

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def clean_matte(im,name='',row=0,col=0):
    a = np.array(im.convert('RGBA')).copy()
    rgb=a[:,:,:3].astype(np.int16)
    stats=dict(matte_pixels=0,enclosed_matte_pixels=0,debris_pixels=0,despill_pixels=0)
    if a[:,:,3].min() < 32 and (a[:,:,3] < 32).mean() > .15:
        # Native transparency is preferred, whenever generation supplies it.
        keep=a[:,:,3]>=128
        magenta_key=False
    # Explicit chroma generation avoids enclosed checkerboard islands. Detect
    # the key on the outside first so spell colors are never guessed globally.
    else:
        magenta=(rgb[:,:,0]>180)&(rgb[:,:,2]>180)&(rgb[:,:,1]<110)
        magenta_key=magenta[0].mean()>.5 or magenta[-1].mean()>.5
        if magenta_key:
            matte=(rgb[:,:,0]-rgb[:,:,1]>65)&(rgb[:,:,2]-rgb[:,:,1]>65)&(rgb[:,:,0]>110)&(rgb[:,:,2]>110)
            if name in ('VFXHermes','EarthsplitterCracks','WayfarerEffects') or (name=='CombatAccents' and row*2+col<3):
                # This sheet contains jade/gold only. Every pink or violet
                # fringe is chroma spill, including enclosed wind gaps.
                matte|=(rgb[:,:,0]>rgb[:,:,1]+2)&(rgb[:,:,2]>rgb[:,:,1]+2)
        else:
            neutral=(rgb.max(2)-rgb.min(2)<=28)&(rgb.min(2)>=82)
            border=np.zeros(neutral.shape,bool)
            border[[0,-1],:]=neutral[[0,-1],:];border[:,[0,-1]]=neutral[:,[0,-1]]
            matte=ndi.binary_propagation(border,mask=neutral)
            labels,_=ndi.label(neutral & ~matte)
            for label,sl in enumerate(ndi.find_objects(labels),1):
                if sl is None:continue
                component=labels[sl]==label;pixels=rgb[sl][component]
                # Checker islands contain both gray and white. Bright uniform
                # spell cores are retained; gray checker holes become alpha.
                luma=pixels.mean(axis=1)
                if len(pixels)>=12 and np.percentile(luma,20)<225 and np.std(luma)>7:
                    chunk=matte[sl];chunk[component]=True
                    stats['enclosed_matte_pixels']+=int(component.sum())
        stats['matte_pixels']=int(matte.sum());keep=~matte
    if name=='VFXAres' and row==2 and col==4:
        # The generated flame below this cell intrudes as a connected purple
        # smoke tab. Remove that neighbor without trimming the red vortex rim.
        yy=np.arange(keep.shape[0])[:,None]
        smoke=(yy>keep.shape[0]*.68)&(rgb[:,:,0]<170)&(rgb[:,:,2]>rgb[:,:,0]*.24)&(rgb[:,:,2]>25)
        tab=yy>keep.shape[0]*.82
        debris=keep&(smoke|tab)
        keep[debris]=False;stats['debris_pixels']+=int(debris.sum())
        groups,_=ndi.label(keep,np.ones((3,3)))
        counts=np.bincount(groups.ravel());counts[0]=0
        debris=keep&(groups!=counts.argmax())
        keep[debris]=False;stats['debris_pixels']+=int(debris.sum())
    # Adjacent-cell shards are very thin, small components touching the crop
    # boundary. Keep detached debris/sparks in the interior of their own frame.
    labels,_=ndi.label(keep,np.ones((3,3)));sizes=np.bincount(labels.ravel())
    largest=max(sizes[1:],default=0)
    for label,sl in enumerate(ndi.find_objects(labels),1):
        if sl is None:continue
        y,x=sl;w=x.stop-x.start;h=y.stop-y.start
        at_edge=x.start<3 or y.start<3 or x.stop>keep.shape[1]-3 or y.stop>keep.shape[0]-3
        if sizes[label]<=8 or (at_edge and (min(w,h)<14 or sizes[label]<largest*.08)):
            selected=labels[sl]==label;keep[sl][selected]=False;stats['debris_pixels']+=int(sizes[label])
    # A neighbor can touch the intended frame through a narrow antialias bridge.
    # Remove only an abrupt thin terminal tab that actually meets a crop edge;
    # normal tapered flame tips and isolated interior particles remain intact.
    for axis in (0,1):
        for flip in (False,True):
            work=np.swapaxes(keep,0,axis)
            if flip:work=work[::-1]
            profile=work.sum(axis=1);maximum=profile.max(initial=0)
            if not maximum or not profile[0]:continue
            count=0
            while count<len(profile)*.13 and profile[count]<=maximum*.15:count+=1
            if 0<count<len(profile)*.13 and profile[count]>max(profile[:count].max(),1)*3.5:
                stats['debris_pixels']+=int(work[:count].sum());work[:count]=False
    # Use solid internal colors to remove a one-pixel pale/chroma fringe while
    # retaining the generated stepped silhouette and bright interior cores.
    distance=ndi.distance_transform_edt(keep)
    core=keep&(distance>=2.5)
    warm_only=name=='WayfarerEffects' or (name=='CombatAccents' and row*2+col<3)
    warm_spill=(rgb[:,:,0]>rgb[:,:,1]+20)&(rgb[:,:,2]>rgb[:,:,1]*.75) if warm_only else np.zeros(keep.shape,bool)
    core&=~warm_spill
    if core.any():
        _,indices=ndi.distance_transform_edt(~core,return_indices=True)
        edge=keep&(distance<=1.5)
        if magenta_key:
            contaminated=edge&(rgb[:,:,0]>rgb[:,:,1]+14)&(rgb[:,:,2]>rgb[:,:,1]+14)
        else:
            contaminated=edge&(rgb.max(2)-rgb.min(2)<52)&(rgb.min(2)>125)
        contaminated|=keep&warm_spill
        nearest=a[indices[0],indices[1],:3]
        a[contaminated,:3]=nearest[contaminated]
        stats['despill_pixels']=int(contaminated.sum())
    a[:,:,3]=keep.astype(np.uint8)*255
    a[a[:,:,3]==0,:3]=0
    return Image.fromarray(a),stats

def bounds(alpha):
    yy,xx=np.where(alpha>32)
    return (int(xx.min()),int(yy.min()),int(xx.max()+1),int(yy.max()+1)) if len(xx) else None

def runtime_region(entry,row,col,size):
    """Existing UV coverage, including row gutters and authored bird regions."""
    w,h=size;name=entry['name']
    if name.startswith('VFX'):
        margins=[[(3,6),(6,6),(6,6),(6,6)],[(2,6),(6,6),(6,2),(6,2)],
                 [(2,6),(2,6),(2,6),(6,2)],[(2,6),(2,6),(2,6),(6,3)],
                 [(6,6)]*4,[(6,6),(3,6),(6,6),(6,6)],
                 [(3,6),(6,6),(3,6),(6,2)],[(6,6)]*4,[(3,3)]*4]
        mx,my=margins[SCHOOLS.index(name[3:])][row]
        return [col*w/8+mx,row*h/4+my,(col+1)*w/8-mx,(row+1)*h/4-my]
    if name=='SpiritWings':
        source=(ROOT/'Source/ProjectRogue/RogueSpiritFrames.inl').read_text()
        frames=re.findall(r'\{([\d.f,]+)\}',source)
        x,y,fw,fh,_,_=map(lambda v:float(v.replace('.f','')),frames[row*8+col].split(','))
        return [x,y,x+fw,y+fh]
    if name=='CombatAccents':
        return [(60,60,568,568),(644,267,1223,370),(88,696,540,1151),(692,705,1170,1173)][row*2+col]
    if name=='EarthsplitterCracks':
        return [(212,227,492,352),(997,203,1637,364),(103,590,813,758),(992,591,1696,757)][row*2+col]
    return [col*w/4+2,row*h/2+2,(col+1)*w/4-2,(row+1)*h/2-2]

def prepare(entry):
    raw=FOLDER/(entry['name']+'-Generated.png')
    if not raw.exists(): return None
    original=ROOT/entry['source'];source=Image.open(original).convert('RGBA')
    generated=Image.open(raw).convert('RGBA')
    output=Image.new('RGBA',source.size,(0,0,0,0)); frames=[]
    cols,rows=entry['columns'],entry['rows']
    for row in range(rows):
        for col in range(cols):
            box=(round(col*source.width/cols),round(row*source.height/rows),round((col+1)*source.width/cols),round((row+1)*source.height/rows))
            rawbox=(round(col*generated.width/cols),round(row*generated.height/rows),round((col+1)*generated.width/cols),round((row+1)*generated.height/rows))
            clean,cleanup=clean_matte(generated.crop(rawbox),entry['name'],row,col);old=source.crop(box)
            # Target the original visible envelope; this preserves the measured
            # source UVs, fixed frame scale and foot/body anchor coordinates.
            target=bounds(np.array(old)[:,:,3]); current=clean.getbbox()
            assert target and current,(entry['name'],row,col,'empty effect')
            exact={'CombatAccents':[(60,60,568,568),(644,267,1223,370),(88,696,540,1151),(692,705,1170,1173)],
                   'EarthsplitterCracks':[(212,227,492,352),(997,203,1637,364),(103,590,813,758),(992,591,1696,757)]}
            if entry['name'] in exact:
                rect=exact[entry['name']][row*cols+col]
                target=(rect[0]-box[0]+2,rect[1]-box[1]+2,rect[2]-box[0]-2,rect[3]-box[1]-2)
            region=runtime_region(entry,row,col,source.size)
            target=(max(target[0],math.ceil(region[0]+1)-box[0]),
                    max(target[1],math.ceil(region[1]+1)-box[1]),
                    min(target[2],math.floor(region[2]-1)-box[0]),
                    min(target[3],math.floor(region[3]-1)-box[1]))
            tw,th=target[2]-target[0],target[3]-target[1]
            cw,ch=current[2]-current[0],current[3]-current[1]
            scale=min(tw/cw,th/ch)
            packed=clean.crop(current).resize((max(1,round(cw*scale)),max(1,round(ch*scale))),Image.Resampling.NEAREST)
            x=box[0]+target[0]+(tw-packed.width)//2
            y=box[1]+target[1]+(th-packed.height)//2
            output.alpha_composite(packed,(x,y))
            frames.append(dict(row=row,column=col,target=target,runtime_region=region,generated_bounds=current,packed=[x,y,packed.width,packed.height],cleanup=cleanup))
    path=FOLDER/(entry['name']+'.png');output.save(path)
    alpha=np.array(output)[:,:,3]
    assert alpha.min()==0 and alpha.max()==255 and (alpha>0).mean()<.88,entry['name']
    # Visual QA uses dark and light backgrounds without changing the production file.
    for label,color in [('Dark',(12,19,20,255)),('Light',(180,173,156,255))]:
        bg=Image.new('RGBA',output.size,color);bg.alpha_composite(output)
        bg.convert('RGB').save(FOLDER/(entry['name']+'-QA-'+label+'.png'))
    return {**entry,'generated':str(raw.relative_to(ROOT)),'prepared':str(path.relative_to(ROOT)),
            'source_sha256':sha(original),'generated_sha256':sha(raw),'prepared_sha256':sha(path),
            'size':list(output.size),'frames':frames,'opaque_fraction':round(float((alpha>0).mean()),4),
            'status':'prepared-not-imported'}

if __name__=='__main__':
    FOLDER.mkdir(parents=True,exist_ok=True)
    ready=[result for entry in ENTRIES if (result:=prepare(entry))]
    (FOLDER/'Manifest.json').write_text(json.dumps(dict(textures=ready,pending=[e['name'] for e in ENTRIES if e['name'] not in {x['name'] for x in ready}]),indent=2))
    print('Prepared pixel effects:',len(ready),'of',len(ENTRIES))
