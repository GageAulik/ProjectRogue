"""Authorized matte cleanup and measured packing of freshly re-authored UI art.

This does not pixelate old art. Raw built-in image generations and old production
sources are preserved. Opaque font text is rendered separately by the game.
"""
from pathlib import Path
import hashlib, json, sys
sys.path.append(str(Path(__file__).resolve().parents[2]/'.tools/art'))
from PIL import Image
import numpy as np
from scipy import ndimage as ndi

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'ArtSource/PixelOverhaul/UI'

SPECS={
    'WayfarerSymbols': dict(original='Wayfarer/WayfarerSymbols.png',asset='/Game/Art/Wayfarer/T_WayfarerSymbols',neutral_min=104,neutral_spread=27,
        holes=[(300,170),(1200,170),(768,160),(250,500),(750,545)]),
    'ChronicleMeters': dict(original='ChronicleUI/ChronicleMeters.png',asset='/Game/Art/ChronicleUI/T_ChronicleMeters',neutral_min=155,neutral_spread=27,holes=[]),
    'StonePanel': dict(original='UI/StonePanel.png',asset='/Game/Art/UI/T_UIStonePanel',neutral_min=178,neutral_spread=25,holes=[]),
    'Button': dict(original='UI/Button.png',asset='/Game/Art/UI/T_UIButton',neutral_min=112,neutral_spread=27,holes=[]),
    'Ornaments': dict(original='UI/Ornaments.png',asset='/Game/Art/UI/T_UIOrnaments',neutral_min=174,neutral_spread=27,
        hole_canvas=(1254,1254),holes=[(784,157),(1097,157),(157,470),(470,470),(784,400),(1097,1097),(441,1095),(543,1092)]),
    'PowerIcons': dict(original='UI/PowerIcons.png',asset='/Game/Art/UI/T_UIPowerIcons',opaque=True),
    'PanIcons': dict(original='Pan/PanIcons.png',asset='/Game/Art/Pan/T_PanIcons',opaque=True),
    'TalentHoplite': dict(original='UI/TalentHoplite.png',asset='/Game/Art/UI/T_UITalentHoplite',opaque=True),
    'TalentHecate': dict(original='UI/TalentHecate.png',asset='/Game/Art/UI/T_UITalentHecate',opaque=True),
    'TalentAtalanta': dict(original='UI/TalentAtalanta.png',asset='/Game/Art/UI/T_UITalentAtalanta',opaque=True),
    'TalentWolf': dict(original='Wayfarer/TalentWolf.png',asset='/Game/Art/Wayfarer/T_TalentWolf',opaque=True),
    'TreeHoplite': dict(original='UI/TreeHoplite.png',asset='/Game/Art/UI/T_UITreeHoplite',opaque=True),
    'TreeHecate': dict(original='UI/TreeHecate.png',asset='/Game/Art/UI/T_UITreeHecate',opaque=True),
    'TreeAtalanta': dict(original='UI/TreeAtalanta.png',asset='/Game/Art/UI/T_UITreeAtalanta',opaque=True),
    'TreeWolf': dict(original='Wayfarer/TreeWolf.png',asset='/Game/Art/Wayfarer/T_TreeWolf',opaque=True),
    'BlessingNeutral': dict(original='ClassicUI/BlessingNeutral.png',asset='/Game/Art/ClassicUI/T_BlessingNeutral',neutral_min=174,neutral_spread=27,holes=[]),
    'BlessingHeader': dict(original='ClassicUI/BlessingHeader.png',asset='/Game/Art/ClassicUI/T_BlessingHeader',neutral_min=174,neutral_spread=27,holes=[]),
    'BlessingCard': dict(original='UI/BlessingCard.png',asset='/Game/Art/UI/T_UIBlessingCard',neutral_min=174,neutral_spread=27,holes=[]),
    'CharacterPortraits': dict(original='UI/CharacterPortraits.png',asset='/Game/Art/UI/T_UICharacterPortraits',opaque=True),
    'RefinementUI': dict(original='Refinement/RefinementUI.png',asset='/Game/Art/Refinement/T_RefinementUI',neutral_min=174,neutral_spread=27,
        hole_canvas=(1254,1254),holes=[(157,200),(470,200),(784,200),(1097,200),(470,1100),(780,1110)]),
    'TalentConnections': dict(original='TalentUI/TalentConnections.png',asset='/Game/Art/TalentUI/T_TalentConnections',neutral_min=174,neutral_spread=27,hole_canvas=(1254,1254),holes=[(310,925)]),
    'Earthsplitter': dict(original='Ascendant/Earthsplitter.png',asset='/Game/Art/Ascendant/T_Earthsplitter',neutral_min=174,neutral_spread=27,holes=[]),
    'PackwardensBond': dict(original='Ascendant/PackwardensBond.png',asset='/Game/Art/Ascendant/T_PackwardensBond',neutral_min=174,neutral_spread=27,hole_canvas=(1254,1254),holes=[(620,340)]),
    'RogueRelics': dict(original='RogueRelics.png',asset='/Game/Art/T_RogueRelics',black_matte=True,neutral_min=0,neutral_spread=12,holes=[(820,160),(820,670)]),
    'GodCards': dict(original='Refinement/GodCards.png',asset='/Game/Art/Refinement/T_GodCards',neutral_min=174,neutral_spread=27,holes=[]),
    'WolfRelics': dict(original='Wayfarer/WolfRelics.png',asset='/Game/Art/Wayfarer/T_WolfRelics',prepared=True),
    'EquipmentExpansion': dict(original='GearUI/EquipmentExpansion.png',asset='/Game/Art/GearUI/T_EquipmentExpansion',prepared=True),
    'EquipmentInterface': dict(original='GearUI/EquipmentInterface.png',asset='/Game/Art/GearUI/T_EquipmentInterface',prepared=True),
    'EquipmentVariants': dict(original='Refinement/EquipmentVariants.png',asset='/Game/Art/Refinement/T_EquipmentVariants',prepared=True),
    'RogueExpansion': dict(original='RogueExpansion.png',asset='/Game/Art/T_RogueExpansion',prepared=True),
}

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def clean(raw,spec):
    im=Image.open(raw).convert('RGBA'); data=np.array(im)
    if spec.get('opaque'):
        return im,{'method':'Opaque generated cell backgrounds retained','removed_pixels':0}
    if data[:,:,3].min()<255:
        return im,{'method':'Preserved generated alpha','removed_pixels':0}
    rgb=data[:,:,:3].astype(np.int16)
    candidate=(rgb.max(2)<=12) if spec.get('black_matte') else (rgb.max(2)-rgb.min(2)<=spec['neutral_spread'])&(rgb.min(2)>=spec['neutral_min'])
    seeds=np.zeros(candidate.shape,bool)
    seeds[[0,-1],:]=candidate[[0,-1],:];seeds[:,[0,-1]]=candidate[:,[0,-1]]
    for x,y in spec.get('holes',[]):
        # Hole coordinates are specified on the original design canvas.
        cw,ch=spec.get('hole_canvas',(1536,1024))
        x=round(x*im.width/cw);y=round(y*im.height/ch)
        assert candidate[y,x],(raw.name,'Non-matte hole seed',x,y,data[y,x].tolist())
        seeds[y,x]=True
    bg=ndi.binary_propagation(seeds,mask=candidate)
    data[bg,3]=0
    # Expand transparent RGB from nearest retained paint to prevent matte fringes
    # if a consumer later enables filtered sampling. Alpha remains hard-edged.
    if bg.any():
        _,indices=ndi.distance_transform_edt(bg,return_indices=True)
        data[bg,:3]=data[indices[0][bg],indices[1][bg],:3]
    # Only the exterior matte seam is treated, never silver/stone inside icons.
    # Generator antialiasing can leave a one-pixel pale fringe beside removed
    # checker squares. Make that seam match the new dark pixel silhouettes.
    edge=(~bg)&ndi.binary_dilation(bg,iterations=1)
    seam=edge&(rgb.max(2)-rgb.min(2)<=32)&(rgb.min(2)>=85)
    data[seam,:3]=(data[seam,:3].astype(np.float32)*.28).astype(np.uint8)
    report={'method':'Border/gutter-connected neutral matte removal; explicit empty frame seeds; RGB edge padding',
        'neutral_min':spec['neutral_min'],'neutral_spread':spec['neutral_spread'],
        'removed_pixels':int(bg.sum()),'retained_pixels':int((~bg).sum()),'darkened_exterior_matte_seam_pixels':int(seam.sum())}
    return Image.fromarray(data),report

def pack_hud(name,im):
    # Components measured on the cleaned generated image, fitted into the old
    # consumer rectangles. This corrects generator drift without changing UVs.
    if name not in ('WayfarerSymbols','ChronicleMeters','RefinementUI','TalentConnections','Ornaments','GodCards'):return im
    data=np.array(im);labels,_=ndi.label(data[:,:,3]>0)
    if name=='WayfarerSymbols':
        parts=[([1],(18,42,1518,306)),([3],(16,303,494,750)),([6],(526,487,1009,604)),
            ([4],(1024,382,1520,447)),([5],(1024,464,1520,529)),
            ([8],(1024,549,1520,613)),([10],(1024,633,1520,697)),
            ([14],(76,777,205,990)),([15],(288,781,474,989)),([16],(535,782,724,987)),
            ([12,17],(791,782,977,987)),([13],(1045,789,1181,985)),([11],(1280,779,1446,987))]
    elif name=='ChronicleMeters':
        parts=[([1],(18,162,757,313)),([2],(785,193,1524,296)),
            ([3],(46,447,722,519)),([4],(812,447,1491,519)),
            ([5],(199,579,572,949)),([6],(1002,604,1352,934))]
    elif name=='RefinementUI':
        parts=[([1],(16,44,308,361)),([2],(329,44,619,361)),([3],(632,44,923,361)),([4],(943,44,1242,361))]
    elif name=='TalentConnections':
        parts=[([1],(740,134,1142,494)),([4],(156,753,472,1066))]
    elif name=='Ornaments':
        groups=[[3],[5],[2],[1],[7],[6],[8],[9],[13],[11,15],[10,14,16,17],[12],[20],[22],[19],[21]]
        parts=[]
        for i,group in enumerate(groups):
            x0=round(i%4*im.width/4)+5;y0=round(i//4*im.height/4)+5
            x1=round((i%4+1)*im.width/4)-5;y1=round((i//4+1)*im.height/4)-5
            parts.append((group,(x0,y0,x1,y1)))
    else:
        parts=[]
        for i,group in enumerate([[3],[1],[4],[2],[8],[7],[6],[9]]):
            parts.append((group,(round(i%4*im.width/4)+4,round(i//4*im.height/2)+4,
                round((i%4+1)*im.width/4)-4,round((i//4+1)*im.height/2)-4)))
    out=im.copy() if name in ('RefinementUI','TalentConnections') else Image.new('RGBA',im.size)
    if name in ('RefinementUI','TalentConnections'):
        for groups,_ in parts:out.putalpha(Image.fromarray(np.where(np.isin(labels,groups),0,np.array(out)[:,:,3]).astype(np.uint8)))
    for owned,box in parts:
        mask=np.isin(labels,owned);yy,xx=np.where(mask)
        assert len(xx)>100,(name,owned,'missing measured component')
        x0,x1=int(xx.min()),int(xx.max())+1;y0,y1=int(yy.min()),int(yy.max())+1
        cut=data[y0:y1,x0:x1].copy();cut[:,:,3][~mask[y0:y1,x0:x1]]=0
        # The frames are UI rails; independent X/Y fitting preserves their exact
        # established well footprints. Icon square proportions remain unchanged.
        width,height=box[2]-box[0],box[3]-box[1]
        if name in ('Ornaments','GodCards'):
            ratio=min(width/cut.shape[1],height/cut.shape[0]);width=round(cut.shape[1]*ratio);height=round(cut.shape[0]*ratio)
        paint=Image.fromarray(cut).resize((width,height),Image.Resampling.NEAREST)
        out.alpha_composite(paint,(box[0]+(box[2]-box[0]-width)//2,box[1]+(box[3]-box[1]-height)//2))
    return out

def main():
    records=[]
    for name,spec in SPECS.items():
        raw=ART/(name+'-Generated.png')
        if not raw.exists():continue
        original=ROOT/'ArtSource'/spec['original']
        original_size=Image.open(original).size
        output=ART/(name+'.png')
        if spec.get('prepared'):
            metadata=ART/(name+'-Cleanup.json')
            if not metadata.exists():metadata=ART/(name+'-Metadata.json')
            if not output.exists() or not metadata.exists():continue
            im=Image.open(output).convert('RGBA')
            report=json.loads(metadata.read_text(encoding='utf-8'))
        else:
            im,report=clean(raw,spec)
        if im.size!=original_size:
            assert not spec.get('prepared'),(name,'Prepared dimensions differ from original')
            im=im.resize(original_size,Image.Resampling.NEAREST)
        im=pack_hud(name,im)
        if not spec.get('prepared'):im.save(output)
        # Preview composites are evidence only, never imported.
        for background,label in [((13,22,23,255),'Dark'),((222,218,205,255),'Light')]:
            preview=Image.new('RGBA',im.size,background);preview.alpha_composite(im)
            preview.save(ART/(name+'-Review-'+label+'.png'))
        records.append(dict(name=name,source=str(output.relative_to(ROOT)),raw=str(raw.relative_to(ROOT)),
            original=str(original.relative_to(ROOT)),asset=spec['asset'],width=im.width,height=im.height,
            source_sha256=sha(output),raw_sha256=sha(raw),original_sha256=sha(original),
            prompt=str((ART/(name+'-Prompt.txt')).relative_to(ROOT)),cleanup=report,
            status='staged; runtime geometry and appearance review pending'))
    # Focus is a native tint on exactly the same pixels and bounds. This avoids
    # independently generated frame drift when mouse/keyboard focus changes.
    if any(r['name']=='BlessingNeutral' for r in records):
        record=dict(next(r for r in records if r['name']=='BlessingNeutral'))
        record.update(name='BlessingHover',asset='/Game/Art/ClassicUI/T_BlessingHover',
            original='ArtSource/ClassicUI/BlessingHover.png',original_sha256=sha(ROOT/'ArtSource/ClassicUI/BlessingHover.png'),
            reuse='Neutral frame pixels; native bright warm focus tint')
        records.append(record)
    (ART/'ImportManifest.json').write_text(json.dumps({'schema':1,'method':'Built-in image re-authoring plus authorized alpha cleanup/packing',
        'textures':records},indent=2),encoding='utf-8')
    print('Staged',len(records),'pixel UI textures; originals unchanged')

if __name__=='__main__':main()
