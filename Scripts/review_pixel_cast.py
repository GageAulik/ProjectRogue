"""Verify measured cast sheets and write contact proofs for visual inspection."""
from pathlib import Path
import hashlib
import json
from PIL import Image,ImageDraw
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'ArtSource/PixelOverhaul/Cast'
rows=[];total=0
for path in sorted(ART.glob('*-Frames.json')):
    meta=json.loads(path.read_text());name=path.name.removesuffix('-Frames.json')
    texture=Image.open(ART/meta['source']);rgba=np.array(texture)
    assert texture.size==tuple(meta['size'])
    assert hashlib.sha256((ART/meta['source']).read_bytes()).hexdigest()==meta['sha256']
    oldratio=[meta['pose_grid'][i]/meta['original_size'][i] for i in range(2)]
    newratio=[meta['grid'][i]/meta['size'][i] for i in range(2)]
    assert oldratio==newratio
    for frame in meta['frames']:
        x0,y0,x1,y1=frame['rect'];px,py=frame['pivot']
        assert 0<=x0<=px<=x1<=texture.width and 0<=y0<=py<=y1<=texture.height,(name,frame['index'])
        assert frame['alpha_pixels']>20 and frame['neighbor_pose_pixels_admitted']==0
    assert sum(f['alpha_pixels'] for f in meta['frames'])==int((rgba[:,:,3]>16).sum())
    total+=len(meta['frames'])
    rows.append(dict(name=name,source=meta['source'],raw_source=meta['raw_source'],sha256=meta['sha256'],
                     frames=len(meta['frames']),anchors_inside_bounds=True,neighbor_pixels=0,
                     original_world_pixel_ratio=oldratio,world_pixel_ratio=newratio,
                     matte=meta['cleanup'].get('matte','border-connected cleanup')))
    for variant in range(2 if len(meta['frames'])==32 else 1):
        frames=meta['frames'][variant*16:(variant+1)*16] if len(meta['frames'])==32 else meta['frames']
        columns=4;cell=260;header=35;rowheight=260
        proof=Image.new('RGBA',(columns*cell,header+rowheight*((len(frames)+3)//4)),(20,25,27,255))
        draw=ImageDraw.Draw(proof);draw.text((10,10),name+' / '+str(variant),fill='white')
        for i,frame in enumerate(frames):
            sprite=texture.crop(frame['rect']);sprite.thumbnail((cell-18,rowheight-35),Image.Resampling.NEAREST)
            x=(i%columns)*cell+(cell-sprite.width)//2;y=header+(i//columns)*rowheight+rowheight-10-sprite.height
            if i%2:
                draw.rectangle(((i%columns)*cell,header+(i//columns)*rowheight,(i%columns+1)*cell,header+(i//columns+1)*rowheight),fill=(176,161,133))
            proof.alpha_composite(sprite,(x,y));draw.text(((i%columns)*cell+8,header+(i//columns)*rowheight+5),str(frame['index']),fill='white')
        proof.save(ART/f'{name}-Poses-{variant}-Review.png')
manifest=dict(animation_sheets=len(rows),frames=total,all_anchors_inside_measured_bounds=True,
              all_original_world_pixel_ratios_preserved=True,all_retained_alpha_pixels_assigned_once=True,
              sheets=rows,main_portraits=json.loads((ART/'CombatPortraits-Regions.json').read_text()))
(ART/'Coverage.json').write_text(json.dumps(manifest,indent=2))
print(f'{len(rows)} animation sheets; {total} frames; all anchors, pixel ratios and alpha coverage valid.')
