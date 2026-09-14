"""Measured packing for re-authored RogueExpansion, preserving the live 4x4 UVs."""
from pathlib import Path
import hashlib, json, sys, math
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'.tools/art'))
import numpy as np
from PIL import Image
from scipy import ndimage as ndi
from prepare_pixel_effects import clean_matte
from prepare_pixel_environment import native

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'ArtSource/PixelOverhaul/UI'
RAW=ART/'RogueExpansion-Generated.png'
SOURCE=ROOT/'ArtSource/RogueExpansion.png'

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    clean,cleanup=clean_matte(Image.open(RAW),'RogueExpansion')
    rgba=np.array(clean);labels,_=ndi.label(rgba[:,:,3]>0,np.ones((3,3)))
    # Generated grid drift is corrected by measured connected subjects instead
    # of slicing through feet, axe blades or the staff. The detached oracle
    # flame and all segments of the bowstring remain with their subject.
    groups=[[4],[2],[3],[1],[9],[6,10],[7],[8],
            [15],[12],[13,16,17,18,19,20,21],[14],[24],[22],[23],[25]]
    names=['Harpy','Skeleton Archer','Gorgon','Hellhound','Minotaur','Oracle',
           'Portal','Shrine','Armory','Spear','Bow','Staff','Armor','Winged Sandals',
           'Sun Amulet','Laurel']
    original=Image.open(SOURCE).convert('RGBA');old=np.array(original)
    output=Image.new('RGBA',original.size);frames=[]
    for index,ids in enumerate(groups):
        mask=np.isin(labels,ids);yy,xx=np.where(mask)
        assert len(xx)>1000,(index,'Missing generated subject')
        x0,x1=int(xx.min()),int(xx.max())+1;y0,y1=int(yy.min()),int(yy.max())+1
        cut=rgba[y0:y1,x0:x1].copy();cut[~mask[y0:y1,x0:x1]]=0
        cw,ch=x1-x0,y1-y0;logical_scale=32/max(cw,ch)
        subject=native(Image.fromarray(cut),round(cw*logical_scale),round(ch*logical_scale),18)
        col=index%4;row=index//4
        box=(round(col*original.width/4),round(row*original.height/4),
             round((col+1)*original.width/4),round((row+1)*original.height/4))
        old_subject=Image.fromarray(old[box[1]:box[3],box[0]:box[2]])
        target=old_subject.getbbox();assert target
        # A three-pixel atlas gutter protects the unchanged fractional UVs.
        target=(max(box[0]+target[0],math.ceil(col*original.width/4+3)),
                max(box[1]+target[1],math.ceil(row*original.height/4+3)),
                min(box[0]+target[2],math.floor((col+1)*original.width/4-3)),
                min(box[1]+target[3],math.floor((row+1)*original.height/4-3)))
        scale=min((target[2]-target[0])/subject.width,(target[3]-target[1])/subject.height)
        sprite=subject.resize((round(subject.width*scale),round(subject.height*scale)),Image.Resampling.NEAREST)
        x=target[0]+(target[2]-target[0]-sprite.width)//2
        # Match original feet and prop bases. The equipment row is centered.
        y=target[3]-sprite.height if index<9 else target[1]+(target[3]-target[1]-sprite.height)//2
        output.alpha_composite(sprite,(x,y))
        frames.append(dict(index=index,name=names[index],components=ids,generated_bounds=[x0,y0,x1,y1],
                           logical_size=list(subject.size),target=list(target),packed=[x,y,sprite.width,sprite.height]))
    out=ART/'RogueExpansion.png';output.save(out)
    a=np.array(output);checks=[]
    checks.append(('Original 1254-square canvas',output.size==original.size==(1254,1254)))
    checks.append(('Binary alpha',set(np.unique(a[:,:,3]))=={0,255}))
    checks.append(('Transparent RGB clear',bool((a[a[:,:,3]==0,:3]==0).all())))
    for f in frames:
        i=f['index'];x,y,w,h=f['packed'];col=i%4;row=i//4
        checks.append((f['name']+' entirely inside live grid cell',
                       x>col*1254/4+2 and y>row*1254/4+2 and x+w<(col+1)*1254/4-2 and y+h<(row+1)*1254/4-2))
        checks.append((f['name']+' nonempty',bool((a[y:y+h,x:x+w,3]>0).any())))
    assert all(v for _,v in checks),[c for c in checks if not c[1]]
    for label,color in [('Dark',(13,22,23,255)),('Light',(222,218,205,255))]:
        bg=Image.new('RGBA',output.size,color);bg.alpha_composite(output);bg.save(ART/f'RogueExpansion-Review-{label}.png')
    metadata=dict(name='RogueExpansion',asset='/Game/Art/T_RogueExpansion',
                  source=str(out.relative_to(ROOT)),raw=str(RAW.relative_to(ROOT)),original=str(SOURCE.relative_to(ROOT)),
                  source_sha256=sha(out),raw_sha256=sha(RAW),original_sha256=sha(SOURCE),
                  prompt='ArtSource/PixelOverhaul/UI/RogueExpansion-Prompt.txt',width=1254,height=1254,
                  frames=frames,cleanup=cleanup,validation={'passed':len(checks),'failed':0},
                  status='staged; runtime appearance review pending')
    (ART/'RogueExpansion-Metadata.json').write_text(json.dumps(metadata,indent=2))
    print('Prepared RogueExpansion: 16 subjects;',len(checks),'checks passed')

if __name__=='__main__':main()
