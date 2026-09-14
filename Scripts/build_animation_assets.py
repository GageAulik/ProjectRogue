"""Import original whole animation sheets. No raster splitting, editing, or resampling.

Run after compiling ProjectRogueEditor, through Unreal's Python commandlet.
"""
from pathlib import Path
import json
import unreal

ROOT = Path(unreal.Paths.project_dir())
DEST = '/Game/Art/Animations'
NAMES = ('HeroSpear', 'HeroBow', 'HeroStaff', 'ShadeShield', 'SpiritBeast',
         'EliteBoss', 'HarpyArcher', 'GorgonHound', 'MinotaurOracle',
         'HecateSpear', 'HecateBow', 'HecateStaff', 'AtalantaBow', 'SkeletonWarriorArcher', 'GhostGraveCaptain')
measurements = json.loads((ROOT/'ArtSource'/'Animations'/'frame-measurements.json').read_text(encoding='utf-8'))
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
textures = {}
for name in NAMES:
    source = ROOT / 'ArtSource' / 'Animations' / f'{name}.png'
    assert source.exists(), f'Missing animation source {source}'
    path = f'{DEST}/T_{name}'
    tex = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not tex:
        task = unreal.AssetImportTask()
        task.filename = str(source)
        task.destination_path = DEST
        task.destination_name = f'T_{name}'
        task.automated = True
        task.save = True
        task.replace_existing = False
        tools.import_asset_tasks([task])
        tex = unreal.load_asset(path)
    assert tex, f'Failed import {path}'
    tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('never_stream', True)
    tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    textures[name] = tex

path = f'{DEST}/M_RogueAnimated'
mat = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not mat:
    mat = tools.create_asset('M_RogueAnimated', DEST, unreal.Material, unreal.MaterialFactoryNew())
if mat:
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided', True)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property('opacity_mask_clip_value', .25)
    def expr(cls):
        return lib.create_material_expression(mat, cls)
    def connect(a, output, b, input_name):
        assert lib.connect_material_expressions(a, output, b, input_name)
    def scalar(name, value):
        node = expr(unreal.MaterialExpressionScalarParameter)
        node.set_editor_property('parameter_name', name)
        node.set_editor_property('default_value', value)
        return node
    coord = expr(unreal.MaterialExpressionTextureCoordinate)
    scale = expr(unreal.MaterialExpressionAppendVector)
    connect(scalar('UScale', .25), '', scale, 'A')
    connect(scalar('VScale', .2), '', scale, 'B')
    scaled = expr(unreal.MaterialExpressionMultiply)
    connect(coord, '', scaled, 'A')
    connect(scale, '', scaled, 'B')
    offset = expr(unreal.MaterialExpressionAppendVector)
    connect(scalar('UOffset', 0), '', offset, 'A')
    connect(scalar('VOffset', 0), '', offset, 'B')
    uv = expr(unreal.MaterialExpressionAdd)
    connect(scaled, '', uv, 'A')
    connect(offset, '', uv, 'B')
    sample = expr(unreal.MaterialExpressionTextureSampleParameter2D)
    sample.set_editor_property('parameter_name', 'AtlasTexture')
    sample.set_editor_property('texture', textures['HeroSpear'])
    connect(uv, '', sample, 'UVs')
    tint = expr(unreal.MaterialExpressionVectorParameter)
    tint.set_editor_property('parameter_name', 'Tint')
    tint.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
    color = expr(unreal.MaterialExpressionMultiply)
    connect(sample, 'RGB', color, 'A')
    connect(tint, '', color, 'B')
    assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    envelope = expr(unreal.MaterialExpressionCustom)
    inputs = []
    item = unreal.CustomInput(); item.set_editor_property('input_name', 'UV'); inputs.append(item)
    for index in range(16):
        item = unreal.CustomInput(); item.set_editor_property('input_name', f'P{index}'); inputs.append(item)
    envelope.set_editor_property('inputs', inputs)
    envelope.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    envelope.set_editor_property('code', 'float inside=1;\n' + '\n'.join(
        f'inside *= lerp(1.0, step(dot(P{i}.xy,UV),P{i}.z+0.0000001), P{i}.w);' for i in range(16)) + '\nreturn inside;')
    connect(uv, '', envelope, 'UV')
    for index in range(16):
        parameter = expr(unreal.MaterialExpressionVectorParameter)
        parameter.set_editor_property('parameter_name', f'FrameClip{index}')
        parameter.set_editor_property('default_value', unreal.LinearColor(0,0,1,0))
        connect(parameter, 'RGBA', envelope, f'P{index}')
    opacity = expr(unreal.MaterialExpressionMultiply)
    connect(sample, 'A', opacity, 'A')
    connect(envelope, '', opacity, 'B')
    assert lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY_MASK)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)

# Editable catalog assets mirror the native definitions, without replacing authored overrides.
profile_class = unreal.load_class(None, '/Script/ProjectRogue.RogueAnimationProfile')
assert profile_class
enemy_names = ('Shade', 'Shield', 'Spirit', 'Beast', 'Elite', 'Boss', 'Harpy', 'Archer', 'Gorgon', 'Hound', 'Minotaur', 'Oracle')
ally_names = ('SkeletonWarrior', 'SkeletonArcher', 'Ghost', 'GraveCaptain')
for profile_id in ('HopliteSpear', 'HopliteBow', 'HopliteStaff', 'HecateSpear', 'HecateBow', 'HecateStaff', 'AtalantaBow') + enemy_names + ally_names:
    asset_path = f'{DEST}/DA_{profile_id}'
    asset = unreal.load_asset(asset_path) if unreal.EditorAssetLibrary.does_asset_exist(asset_path) else None
    hero = profile_id.startswith(('Hoplite', 'Hecate', 'Atalanta'))
    index = 0 if hero else ally_names.index(profile_id) if profile_id in ally_names else enemy_names.index(profile_id)
    sheet = profile_id.replace('Hoplite', 'Hero') if hero else ('SkeletonWarriorArcher', 'GhostGraveCaptain')[index // 2] if profile_id in ally_names else NAMES[3 + index // 2]
    offset = 0 if hero else (index % 2) * 16
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', profile_class)
    if not asset:
        asset = tools.create_asset(f'DA_{profile_id}', DEST, profile_class, factory)
    assert asset
    asset.set_editor_property('texture', textures[sheet])
    asset.set_editor_property('columns', 4)
    asset.set_editor_property('rows', 5 if hero else 8)
    layouts = {}
    width, height = measurements[sheet]['size']
    for frame in measurements[sheet]['frames']:
        layout = unreal.RogueAnimationFrame()
        x0,y0,x1,y1 = frame['rect']; px,py = frame['pivot']
        layout.set_editor_property('uv_min', unreal.Vector2D(x0/width,y0/height))
        layout.set_editor_property('uv_max', unreal.Vector2D(x1/width,y1/height))
        layout.set_editor_property('anchor', unreal.Vector2D(px/width,py/height))
        layout.set_editor_property('clip_planes', [unreal.Vector4(*p) for p in frame['clip_planes']])
        layouts[frame['index']] = layout
    asset.set_editor_property('frame_layouts', layouts)
    clips = {}
    for state, first, count, fps, loop in (
        (unreal.RogueAnimationState.IDLE, 0, 2, 3., True),
        (unreal.RogueAnimationState.HIT, 2, 2, 14., False),
        (unreal.RogueAnimationState.MOVE, 4, 4, 10., True),
        (unreal.RogueAnimationState.ATTACK, 8, 4, 10. if hero else 7., False),
        (unreal.RogueAnimationState.DEATH, 12, 4, 7., False)):
        clip = unreal.RogueAnimationClip()
        for key, value in dict(first_frame=offset + first, frame_count=count, frames_per_second=fps, loop=loop, release_frame=2).items():
            clip.set_editor_property(key, value)
        clips[state] = clip
    if hero:
        clip = unreal.RogueAnimationClip()
        for key, value in dict(first_frame=16, frame_count=4, frames_per_second=20., loop=False).items():
            clip.set_editor_property(key, value)
        clips[unreal.RogueAnimationState.DODGE] = clip
    asset.set_editor_property('clips', clips)
    unreal.EditorAssetLibrary.save_loaded_asset(asset)

report = {'textures': [f'{DEST}/T_{name}' for name in NAMES], 'material': path,
          'grid': {'hero': [4, 5], 'paired_enemies': [4, 8]}, 'raster_processing': 'none'}
(ROOT / 'Saved' / 'AnimationImportReport.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('PROJECTROGUE_ANIMATION_READY ' + json.dumps(report))
