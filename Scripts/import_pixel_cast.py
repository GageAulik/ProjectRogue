"""Unreal commandlet: import prepared coarse cast art and measured profiles.

Original sources stay preserved. Frame indices, clip maps, release times, IDs
and effective source-pixel/world scale are invariant. Only prepared metadata
files are imported; raw generation is never considered production-ready.
"""
from pathlib import Path
import hashlib
import json
import re
import shutil
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
ART=ROOT/'ArtSource/PixelOverhaul/Cast'
BACKUP=ROOT/'Saved/PixelOverhaulBackup'
PAIRS={'ShadeShield':['Shade','Shield'],'SpiritBeast':['Spirit','Beast'],
       'EliteBoss':['Elite','Boss'],'HarpyArcher':['Harpy','Archer'],
       'GorgonHound':['Gorgon','Hound'],'MinotaurOracle':['Minotaur','Oracle'],
       'SkeletonWarriorArcher':['SkeletonWarrior','SkeletonArcher'],
       'GhostGraveCaptain':['Ghost','GraveCaptain']}
tools=unreal.AssetToolsHelpers.get_asset_tools()
profile_class=unreal.load_class(None,'/Script/ProjectRogue.RogueAnimationProfile')
assert profile_class

def backup(asset_path):
    relative=Path(asset_path.removeprefix('/Game/')).with_suffix('.uasset')
    source=ROOT/'Content'/relative
    target=BACKUP/'Content'/relative
    if source.exists() and not target.exists():
        target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(source,target)

def signature(clips):
    return {str(k):[int(v.get_editor_property('first_frame')),int(v.get_editor_property('frame_count')),
                   float(v.get_editor_property('frames_per_second')),bool(v.get_editor_property('loop')),
                   int(v.get_editor_property('release_frame'))] for k,v in clips.items()}

def default_hero_clips():
    clips={}
    for state,first,count,fps,loop,release in [('IDLE',0,2,3.,True,2),('HIT',2,2,14.,False,2),
            ('MOVE',4,4,10.,True,2),('ATTACK',8,4,10.,False,2),('DEATH',12,4,7.,False,2),
            ('DODGE',16,4,20.,False,2)]:
        clip=unreal.RogueAnimationClip()
        for key,value in dict(first_frame=first,frame_count=count,frames_per_second=fps,loop=loop,release_frame=release).items():
            clip.set_editor_property(key,value)
        clips[getattr(unreal.RogueAnimationState,state)]=clip
    return clips

command=unreal.SystemLibrary.get_command_line()
selection=re.search(r'-RoguePixelCast=([^\s]+)',command)
selected=set(selection.group(1).split(',')) if selection else None
reports=[]
for meta_path in sorted(ART.glob('*-Frames.json')):
    name=meta_path.name.removesuffix('-Frames.json')
    if selected and name not in selected:continue
    meta=json.loads(meta_path.read_text())
    source=ART/meta['source']
    assert source.parent==ART and source.exists()
    assert hashlib.sha256(source.read_bytes()).hexdigest()==meta['sha256']
    assert all(f['neighbor_pose_pixels_admitted']==0 for f in meta['frames'])
    assert len(meta['frames'])==(16 if name=='AlphaWolf' else 32 if name in PAIRS else 20)
    destination='/Game/Art/Wayfarer' if name=='WolfMotion' else '/Game/Art/Pan' if name=='AlphaWolf' else '/Game/Art/Animations'
    path=f'{destination}/T_{name}'
    backup(path)
    task=unreal.AssetImportTask()
    for key,value in dict(filename=str(source),destination_path=destination,destination_name=f'T_{name}',
            automated=True,save=True,replace_existing=True).items():task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    texture=unreal.load_asset(path);assert texture,path
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
            address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    ids=PAIRS[name] if name in PAIRS else ['StyxWolf','StyxWolfSword'] if name=='WolfMotion' else ['AlphaWolf'] if name=='AlphaWolf' else [name.replace('Hero','Hoplite')]
    if name=='HeroSpear':ids.append('Hoplite')
    if name=='HecateStaff':ids.append('Hecate')
    if name=='AtalantaBow':ids.append('Atalanta')
    width,height=meta['size'];layouts={}
    for f in meta['frames']:
        layout=unreal.RogueAnimationFrame();x0,y0,x1,y1=f['rect'];px,py=f['pivot']
        layout.set_editor_property('uv_min',unreal.Vector2D(x0/width,y0/height))
        layout.set_editor_property('uv_max',unreal.Vector2D(x1/width,y1/height))
        layout.set_editor_property('anchor',unreal.Vector2D(px/width,py/height))
        layout.set_editor_property('clip_planes',[unreal.Vector4(*p) for p in f['clip_planes']])
        layouts[f['index']]=layout
    profiles=[]
    for identity in ids:
        profile_path=f'/Game/Art/Animations/DA_{identity}'
        backup(profile_path)
        profile=unreal.load_asset(profile_path)
        created=profile is None
        if created:
            assert name=='WolfMotion' or identity in ('Hoplite','Hecate','Atalanta'),f'Missing established profile {identity}'
            factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',profile_class)
            profile=tools.create_asset(f'DA_{identity}','/Game/Art/Animations',profile_class,factory)
            canonical=unreal.load_asset(f'/Game/Art/Animations/DA_{ids[0]}') if name!='WolfMotion' else None
            profile.set_editor_property('clips',canonical.get_editor_property('clips') if canonical else default_hero_clips())
        before=signature(profile.get_editor_property('clips'))
        profile.set_editor_property('texture',texture)
        profile.set_editor_property('columns',meta['grid'][0]);profile.set_editor_property('rows',meta['grid'][1])
        profile.set_editor_property('frame_layouts',layouts)
        assert signature(profile.get_editor_property('clips'))==before,'Animation gameplay clocks changed'
        assert unreal.EditorAssetLibrary.save_loaded_asset(profile)
        profiles.append(dict(id=identity,path=profile_path,clips=before,created=created))
    original_ratio=[meta['pose_grid'][0]/meta['original_size'][0],meta['pose_grid'][1]/meta['original_size'][1]]
    new_ratio=[meta['grid'][0]/width,meta['grid'][1]/height]
    assert original_ratio==new_ratio,'World pixel density changed'
    reports.append(dict(name=name,texture=path,source=str(source),sha256=meta['sha256'],frames=len(layouts),
                        grid=meta['grid'],profiles=profiles,source_pixels_resampled=False,neighbor_pixels=0,
                        original_world_scale_per_pixel=original_ratio,world_scale_per_pixel=new_ratio,world_pixel_scale_preserved=True))
portrait_meta_path=ART/'CombatPortraits-Regions.json'
if portrait_meta_path.exists() and (not selected or 'CombatPortraits' in selected):
    meta=json.loads(portrait_meta_path.read_text())
    source=ART/meta['source']
    assert source.parent==ART and hashlib.sha256(source.read_bytes()).hexdigest()==meta['sha256']
    path='/Game/Art/Pan/T_CombatPortraits'
    backup(path)
    task=unreal.AssetImportTask()
    for key,value in dict(filename=str(source),destination_path='/Game/Art/Pan',destination_name='T_CombatPortraits',
            automated=True,save=True,replace_existing=True).items():task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    texture=unreal.load_asset(path);assert texture
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
            address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    reports.append(dict(name='CombatPortraits',texture=path,source=str(source),sha256=meta['sha256'],frames=0,
                        portraits=meta['portraits'],hud_wolf_region=meta['hud_wolf_region']))
report_path=ROOT/'Saved/PixelCastImport.json'
report_path.write_text(json.dumps(reports,indent=2))
unreal.log('PIXEL CAST IMPORT COMPLETE '+json.dumps(dict(sheets=len(reports),frames=sum(r['frames'] for r in reports))))
