"""Run through Unreal's Python commandlet to import art and author native material/map assets.

Existing assets are preserved. Source art is stored in ArtSource alongside this script.
"""
from pathlib import Path
import json
import unreal

ROOT = Path(unreal.Paths.project_dir())
ART = '/Game/Art'
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(ART)
unreal.EditorAssetLibrary.make_directory('/Game/Maps')

def texture(name, source, clamp):
    path = f'{ART}/{name}'
    tex = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not tex:
        task = unreal.AssetImportTask()
        task.filename = str(ROOT / 'ArtSource' / source)
        task.destination_path = ART
        task.destination_name = name
        task.automated = True
        task.save = True
        task.replace_existing = False
        tools.import_asset_tasks([task])
        tex = unreal.load_asset(path)
    assert tex, f'Import failed: {path}'
    tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('never_stream', True)
    tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP if clamp else unreal.TextureAddress.TA_WRAP)
    tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP if clamp else unreal.TextureAddress.TA_WRAP)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return tex

atlas = texture('T_RogueAtlas', 'RogueAtlas.png', True)
ground = texture('T_StyxGround', 'StyxGround.png', False)
if (ROOT / 'ArtSource' / 'RogueExpansion.png').exists():
    texture('T_RogueExpansion', 'RogueExpansion.png', True)
for elite in ('Minotaur', 'Oracle'):
    if (ROOT / 'ArtSource' / f'Rogue{elite}.png').exists():
        texture(f'T_Rogue{elite}', f'Rogue{elite}.png', True)

def expr(mat, cls, x, y):
    return lib.create_material_expression(mat, cls, x, y)

def connect(a, output, b, input_name):
    assert lib.connect_material_expressions(a, output, b, input_name), f'Cannot connect {a} {output} to {input_name}'

def scalar(mat, name, default, x, y):
    e=expr(mat,unreal.MaterialExpressionScalarParameter,x,y)
    e.set_editor_property('parameter_name',name)
    e.set_editor_property('default_value',default)
    return e

def material(name, tex=None, sprite=False, world_ground=False):
    path=f'{ART}/{name}'
    existing=unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if existing:
        return existing
    mat=tools.create_asset(name,ART,unreal.Material,unreal.MaterialFactoryNew())
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True)
    if sprite:
        mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property('opacity_mask_clip_value',0.25)
    tint=expr(mat,unreal.MaterialExpressionVectorParameter,-200,200)
    tint.set_editor_property('parameter_name','Tint')
    tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
    final=tint
    if tex:
        sample=expr(mat,unreal.MaterialExpressionTextureSampleParameter2D,-400,-50)
        sample.set_editor_property('parameter_name','AtlasTexture' if sprite else 'GroundTexture')
        sample.set_editor_property('texture',tex)
        if world_ground:
            position=expr(mat,unreal.MaterialExpressionWorldPosition,-1500,-100)
            coord=expr(mat,unreal.MaterialExpressionComponentMask,-1300,-100)
            coord.set_editor_property('r',True)
            coord.set_editor_property('g',True)
            coord.set_editor_property('b',False)
            coord.set_editor_property('a',False)
            connect(position,'',coord,'')
            # A chunk is exactly four repeats. Integer chunk rebasing preserves texture phase.
            scale=scalar(mat,'WorldUVScale',1.0/384.0,-1200,80)
        else:
            coord=expr(mat,unreal.MaterialExpressionTextureCoordinate,-1200,-100)
            scale=scalar(mat,'UVScale' if sprite else 'Tiling',0.25 if sprite else 1.0,-1200,80)
        mult=expr(mat,unreal.MaterialExpressionMultiply,-1000,-100)
        connect(coord,'',mult,'A')
        connect(scale,'',mult,'B')
        uv=mult
        if sprite:
            offset=expr(mat,unreal.MaterialExpressionAppendVector,-1000,180)
            u=scalar(mat,'UOffset',0,-1200,250)
            v=scalar(mat,'VOffset',0,-1200,360)
            connect(u,'',offset,'A')
            connect(v,'',offset,'B')
            add=expr(mat,unreal.MaterialExpressionAdd,-700,-100)
            connect(mult,'',add,'A')
            connect(offset,'',add,'B')
            uv=add
        connect(uv,'',sample,'UVs')
        final=expr(mat,unreal.MaterialExpressionMultiply,-50,-40)
        connect(sample,'RGB',final,'A')
        connect(tint,'',final,'B')
        if sprite:
            assert lib.connect_material_property(sample,'A',unreal.MaterialProperty.MP_OPACITY_MASK)
    assert lib.connect_material_property(final,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat

material('M_RogueSprite',atlas,True)
material('M_RogueGround',ground)
material('M_RogueWorldGround',ground,world_ground=True)
material('M_RogueFlat')

map_path='/Game/Maps/ShoresOfStyx'
if not unreal.EditorAssetLibrary.does_asset_exist(map_path):
    world=unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    assert world
    actor_system=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    start=actor_system.spawn_actor_from_class(unreal.PlayerStart,unreal.Vector(0,0,0))
    start.set_actor_label('Hoplite arrival')
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,map_path)

report={'art':[f'{ART}/{name}' for name in ('T_RogueAtlas','T_StyxGround','T_RogueExpansion','T_RogueMinotaur','T_RogueOracle')
               if unreal.EditorAssetLibrary.does_asset_exist(f'{ART}/{name}')],
        'materials':[f'{ART}/M_RogueSprite',f'{ART}/M_RogueGround',f'{ART}/M_RogueWorldGround',f'{ART}/M_RogueFlat'],
        'map':map_path}
(ROOT/'Saved'/'ArtImportReport.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
unreal.log('PROJECTROGUE_ART_READY '+json.dumps(report))
