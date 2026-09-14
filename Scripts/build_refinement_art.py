"""Import original whole PNGs and build their runtime UV/alpha material.

Source images are preserved byte-for-byte; all region selection is performed by
the game. Run with UnrealEditor-Cmd's Python commandlet after compiling.
"""
from pathlib import Path
import json
import unreal

ROOT = Path(unreal.Paths.project_dir())
DEST = '/Game/Art/Refinement'
NAMES = ('RefinementUI', 'GodCards', 'EquipmentVariants', 'SanctuaryProps',
         'SanctuaryFloor', 'EnvironmentMotion', 'VFXZeus', 'VFXAres',
         'VFXDemeter', 'VFXPoseidon', 'VFXAthena', 'VFXArtemis', 'VFXHades', 'VFXHermes')
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
textures = {}
for name in NAMES:
    source = ROOT / 'ArtSource' / 'Refinement' / f'{name}.png'
    assert source.exists(), f'Missing original {source}'
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = DEST
    task.destination_name = f'T_{name}'
    task.automated = True
    task.save = True
    task.replace_existing = True
    tools.import_asset_tasks([task])
    tex = unreal.load_asset(f'{DEST}/T_{name}')
    assert tex
    tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('never_stream', True)
    tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    textures[name] = tex

path = f'{DEST}/M_RogueRefinement'
mat = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not mat:
    mat = tools.create_asset('M_RogueRefinement', DEST, unreal.Material, unreal.MaterialFactoryNew())
assert mat
lib.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided', True)
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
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
connect(scalar('UScale', 1), '', scale, 'A')
connect(scalar('VScale', 1), '', scale, 'B')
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
sample.set_editor_property('texture', textures['EnvironmentMotion'])
connect(uv, '', sample, 'UVs')
tint = expr(unreal.MaterialExpressionVectorParameter)
tint.set_editor_property('parameter_name', 'Tint')
tint.set_editor_property('default_value', unreal.LinearColor(1,1,1,1))
color = expr(unreal.MaterialExpressionMultiply)
connect(sample, 'RGB', color, 'A')
connect(tint, '', color, 'B')
assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
opacity = expr(unreal.MaterialExpressionMultiply)
connect(sample, 'A', opacity, 'A')
connect(tint, 'A', opacity, 'B')
assert lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(mat)
lib.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
report = {'textures': [f'{DEST}/T_{n}' for n in NAMES], 'material': path,
          'source_processing': 'none: original PNGs imported whole', 'opacity': 'texture alpha multiplied by Tint alpha'}
(ROOT/'Saved'/'RefinementImportReport.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('PROJECTROGUE_REFINEMENT_ART_READY ' + json.dumps(report))
