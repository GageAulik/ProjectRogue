"""Create a Canvas-only yellow alpha stroke; leave original scroll assets untouched."""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
source = root / 'ArtSource/PowerScroll/PowerScroll.png'
before = hashlib.sha256(source.read_bytes()).hexdigest()
destination = '/Game/Art/PowerScroll'
texture = unreal.load_asset(destination + '/T_PowerScroll')
assert texture, 'Import the original scroll first'
lib = unreal.MaterialEditingLibrary
material = unreal.load_asset(destination + '/M_ScrollMarkerOutline') or unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    'M_ScrollMarkerOutline', destination, unreal.Material, unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided', True)

def node(kind):
    return lib.create_material_expression(material, kind)

def vector(name, value):
    result = node(unreal.MaterialExpressionVectorParameter)
    result.set_editor_property('parameter_name', name)
    result.set_editor_property('default_value', unreal.LinearColor(*value))
    return result

def custom(code, inputs, output):
    result = node(unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    result.set_editor_property('inputs', pins)
    result.set_editor_property('code', code)
    result.set_editor_property('output_type', output)
    for name, (expression, pin) in inputs.items():
        assert lib.connect_material_expressions(expression, pin, result, name)
    return result

uv = node(unreal.MaterialExpressionTextureCoordinate)
region = vector('Region', (285 / 1254, 192 / 1254, 722 / 1254, 906 / 1254))
step = vector('Step', (.02, .02, 0, 0))
mapped = custom('return RegionRGB.xy+UV*float2(RegionRGB.z,RegionA);',
    {'UV': (uv, ''), 'RegionRGB': (region, 'RGB'), 'RegionA': (region, 'A')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
samples = {}
for y in range(-1, 2):
    for x in range(-1, 2):
        coords = custom(f'return UV+Step.xy*float2({x},{y});',
            {'UV': (mapped, ''), 'Step': (step, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        sample = node(unreal.MaterialExpressionTextureSampleParameter2D)
        sample.set_editor_property('parameter_name', 'ScrollTexture')
        sample.set_editor_property('texture', texture)
        assert lib.connect_material_expressions(coords, '', sample, 'UVs')
        samples['A' + str(len(samples))] = (sample, 'A')

opacity = node(unreal.MaterialExpressionScalarParameter)
opacity.set_editor_property('parameter_name', 'Opacity')
opacity.set_editor_property('default_value', 1)
alpha = custom('float edge=max(max(max(A0,A1),max(A2,A3)),max(max(A5,A6),max(A7,A8))); return saturate(edge-A4)*Opacity;',
    dict(samples, Opacity=(opacity, '')), unreal.CustomMaterialOutputType.CMOT_FLOAT1)
# Canvas emissive is already in display space. Original RGB is drawn separately
# through DrawTexture, preserving its colors and preventing a double-opacity fill.
color = vector('StrokeColor', (1, .84, .06, 1))
assert lib.connect_material_property(color, 'RGB', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(material)
lib.recompile_material(material)
assert unreal.EditorAssetLibrary.save_loaded_asset(material)
assert hashlib.sha256(source.read_bytes()).hexdigest() == before
(root / 'Saved/ScrollMarkerOutlineImport.json').write_text(json.dumps({
    'source_sha256': before, 'source_unchanged': True,
    'material': material.get_path_name(), 'stroke_rgb': [1, .84, .06],
    'scope': 'Off-screen HUD markers only; original RGB and world scroll unchanged',
}, indent=2))
unreal.log('SCROLL MARKER OUTLINE IMPORT COMPLETE')
