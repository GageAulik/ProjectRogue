"""Reuse one unchanged imported crystal; material tint alone identifies XP value."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir())
dest = '/Game/Art/Pursuit'
path = dest + '/M_ExperienceCrystal'
lib = unreal.MaterialEditingLibrary
mat = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not mat:
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'M_ExperienceCrystal', dest, unreal.Material, unreal.MaterialFactoryNew())
assert mat
lib.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided', True)
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)

def node(cls):
    return lib.create_material_expression(mat, cls)

def connect(a, output, b, pin):
    assert lib.connect_material_expressions(a, output, b, pin)

def scalar(name, default):
    n = node(unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('default_value', default)
    return n

coord = node(unreal.MaterialExpressionTextureCoordinate)
scale = node(unreal.MaterialExpressionAppendVector)
connect(scalar('UScale', 1), '', scale, 'A')
connect(scalar('VScale', 1), '', scale, 'B')
scaled = node(unreal.MaterialExpressionMultiply)
connect(coord, '', scaled, 'A')
connect(scale, '', scaled, 'B')
offset = node(unreal.MaterialExpressionAppendVector)
connect(scalar('UOffset', 0), '', offset, 'A')
connect(scalar('VOffset', 0), '', offset, 'B')
uv = node(unreal.MaterialExpressionAdd)
connect(scaled, '', uv, 'A')
connect(offset, '', uv, 'B')
sample = node(unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name', 'AtlasTexture')
sample.set_editor_property('texture', unreal.load_asset(dest + '/T_ExperienceCrystals'))
connect(uv, '', sample, 'UVs')
# Neutral shading lets the same externally created sprite take every tier color.
weights = node(unreal.MaterialExpressionConstant3Vector)
weights.set_editor_property('constant', unreal.LinearColor(.2126, .7152, .0722, 1))
lightness = node(unreal.MaterialExpressionDotProduct)
connect(sample, 'RGB', lightness, 'A')
connect(weights, '', lightness, 'B')
tint = node(unreal.MaterialExpressionVectorParameter)
tint.set_editor_property('parameter_name', 'Tint')
tint.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
color = node(unreal.MaterialExpressionMultiply)
connect(lightness, '', color, 'A')
connect(tint, '', color, 'B')
assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
opacity = node(unreal.MaterialExpressionMultiply)
connect(sample, 'A', opacity, 'A')
connect(tint, 'A', opacity, 'B')
assert lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(mat)
lib.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
(root / 'Saved/CrystalMaterialImport.json').write_text(json.dumps({
    'material': path,
    'source': 'ArtSource/Pursuit/ExperienceCrystals.png',
    'source_processing': 'none; all tiers sample the same original region',
    'color': 'source luminance multiplied by tier tint; original alpha preserved'
}, indent=2))
unreal.log('EXPERIENCE CRYSTAL MATERIAL READY: one original silhouette, color-only tiers')
