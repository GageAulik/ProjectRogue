"""Import only the prepared, original Combat Waves textures and profiles."""
from pathlib import Path
import json,hashlib
import unreal
ROOT=Path(unreal.Paths.project_dir()).resolve();ART=ROOT/'ArtSource/CombatWaves'
manifest=json.loads((ART/'Manifest.json').read_text())
tools=unreal.AssetToolsHelpers.get_asset_tools()
profile_class=unreal.load_class(None,'/Script/ProjectRogue.RogueAnimationProfile')
assert profile_class
reports=[]
for item in manifest:
    name=item['name'];source=ART/item['prepared'];columns,rows=item['grid']
    assert hashlib.sha256(source.read_bytes()).hexdigest()==item['sha256']
    path='/Game/Art/CombatWaves'
    task=unreal.AssetImportTask()
    for key,value in dict(filename=str(source),destination_path=path,destination_name='T_'+name,
        automated=True,save=True,replace_existing=True).items():task.set_editor_property(key,value)
    tools.import_asset_tasks([task]);texture=unreal.load_asset(path+'/T_'+name);assert texture
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
        address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    identity='ShieldSkeleton' if name=='ShieldSkeletonBody' else name
    profile_path='/Game/Art/Animations/DA_'+identity
    profile=unreal.load_asset(profile_path)
    if not profile:
        factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',profile_class)
        profile=tools.create_asset('DA_'+identity,'/Game/Art/Animations',profile_class,factory)
    assert profile
    if identity=='ShieldSkeleton':states=[('IDLE',0,2,3,True,0),('MOVE',2,2,6,True,0),('ATTACK',4,4,8,False,1),('HIT',8,2,12,False,0),('DEATH',10,2,5,False,0)]
    elif identity=='WhirlBat':states=[('IDLE',0,4,12,True,0),('MOVE',0,4,12,True,0),('ATTACK',4,4,16,False,1),('HIT',8,2,14,False,0),('DEATH',10,2,7,False,0)]
    elif identity=='ShieldSkeletonShield':states=[(s,f,1,1,True,0) for s,f in [('IDLE',0),('MOVE',0),('ATTACK',0),('HIT',1),('DEATH',2)]]
    else:states=[(s,0,8,8,True,0) for s in ['IDLE','MOVE','ATTACK','HIT','DEATH']]
    clips={}
    for state,first,count,fps,loop,release in states:
        clip=unreal.RogueAnimationClip()
        for key,value in dict(first_frame=first,frame_count=count,frames_per_second=float(fps),loop=loop,release_frame=release).items():clip.set_editor_property(key,value)
        clips[getattr(unreal.RogueAnimationState,state)]=clip
    # Same bottom-center pivot on body and shield layers. Bat body stays fixed through flaps.
    layouts={}
    cell=item['cell']
    for i in range(columns*rows):
        layout=unreal.RogueAnimationFrame();x=i%columns;y=i//columns
        layout.set_editor_property('uv_min',unreal.Vector2D(x/columns,y/rows))
        layout.set_editor_property('uv_max',unreal.Vector2D((x+1)/columns,(y+1)/rows))
        pivot_y=60/64 if cell==64 else 21/24
        layout.set_editor_property('anchor',unreal.Vector2D((x+.5)/columns,(y+pivot_y)/rows));layouts[i]=layout
    for key,value in dict(texture=texture,columns=columns,rows=rows,clips=clips,frame_layouts=layouts).items():profile.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile)
    reports.append(dict(id=identity,texture=texture.get_path_name(),profile=profile.get_path_name(),frames=len(layouts),sha256=item['sha256']))
(ROOT/'Saved/CombatWavesImport.json').write_text(json.dumps(reports,indent=2))
unreal.log('COMBAT WAVES IMPORT COMPLETE '+json.dumps(reports))
