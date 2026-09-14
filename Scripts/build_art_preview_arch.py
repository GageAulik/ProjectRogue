"""Create the preview arch's two-anchor reprojection material; no raster edits."""
from pathlib import Path
import json
import unreal

destination = '/Game/Art/ArtPreview'
path = destination + '/M_ArtPreviewArch'
material = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if material is None:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'M_ArtPreviewArch', destination, unreal.Material, unreal.MaterialFactoryNew())
assert material
lib = unreal.MaterialEditingLibrary
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided', True)
material.set_editor_property('disable_depth_test', False)

def expression(kind):
    return lib.create_material_expression(material, kind)

def connect(source, output, target, input_name):
    assert lib.connect_material_expressions(source, output, target, input_name)

def scalar(name, default):
    node = expression(unreal.MaterialExpressionScalarParameter)
    node.set_editor_property('parameter_name', name)
    node.set_editor_property('default_value', default)
    return node

def vector(name, default):
    node = expression(unreal.MaterialExpressionVectorParameter)
    node.set_editor_property('parameter_name', name)
    node.set_editor_property('default_value', unreal.LinearColor(*default))
    return node

def custom(code, output_type, inputs):
    node = expression(unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    node.set_editor_property('inputs', pins)
    node.set_editor_property('output_type', output_type)
    node.set_editor_property('code', code)
    for name, (source, output) in inputs.items():
        connect(source, output, node, name)
    return node

uv = expression(unreal.MaterialExpressionTextureCoordinate)
mapped_uv = custom('return UV*float2(UScale,VScale)+float2(UOffset,VOffset);',
    unreal.CustomMaterialOutputType.CMOT_FLOAT2, {
        'UV': (uv, ''), 'UScale': (scalar('UScale', 1.), ''),
        'VScale': (scalar('VScale', 1.), ''), 'UOffset': (scalar('UOffset', 0.), ''),
        'VOffset': (scalar('VOffset', 0.), '')})
sample = expression(unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name', 'AtlasTexture')
texture = unreal.load_asset(destination + '/T_ObliqueArch')
assert texture, 'Import the measured arch texture before building its material'
sample.set_editor_property('texture', texture)
connect(mapped_uv, '', sample, 'UVs')
tint = vector('Tint', (1., 1., 1., 1.))
color = expression(unreal.MaterialExpressionMultiply)
opacity = expression(unreal.MaterialExpressionMultiply)
connect(sample, 'RGB', color, 'A')
connect(tint, '', color, 'B')
connect(sample, 'A', opacity, 'A')
connect(tint, 'A', opacity, 'B')
assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)

# The caller faces the undeformed plane toward the current camera. A vertical
# scale plus horizontal-to-vertical shear then preserves the painted ground
# contacts while keeping pillar edges vertical. UV remains the original art.
wpo = custom(
    'return WorldDown*((VerticalScale-1.0)*(UV.y-0.5)*Height+Shear*(UV.x-0.5)*Width);',
    unreal.CustomMaterialOutputType.CMOT_FLOAT3, {
        'UV': (uv, ''), 'WorldDown': (vector('ArchWorldDown', (0., 0., -1., 0.)), ''),
        'VerticalScale': (scalar('ArchVerticalScale', 1.), ''),
        'Shear': (scalar('ArchShear', 0.), ''), 'Width': (scalar('ArchWidth', 480.), ''),
        'Height': (scalar('ArchHeight', 480.), '')})
assert lib.connect_material_property(wpo, '', unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
lib.layout_material_expressions(material)
lib.recompile_material(material)
assert unreal.EditorAssetLibrary.save_loaded_asset(material)
root = Path(unreal.Paths.project_dir())
(root / 'Saved/ArtPreviewArchImport.json').write_text(json.dumps(dict(
    material=path, method='Same-yaw two-ground-anchor camera-plane shear',
    parameters=['ArchWorldDown', 'ArchVerticalScale', 'ArchShear', 'ArchWidth', 'ArchHeight'],
    blend='translucent', depth_test=True, source_raster_changes='None'), indent=2), encoding='utf-8')
unreal.log('ART PREVIEW ARCH READY: alpha/tint preserved, two-anchor world-position reprojection.')
