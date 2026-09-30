"""Preserve the original icon atlas; sample each cell at an effective 32px grid."""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
source = root / 'ArtSource/Mastery/MasteryIcons.png'
before = hashlib.sha256(source.read_bytes()).hexdigest()
destination = '/Game/Art/Mastery'
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
texture = unreal.load_asset(destination + '/T_MasteryIcons')
assert texture, 'Import the original mastery atlas first'
material = unreal.load_asset(destination + '/M_UIIconPixel32') or tools.create_asset(
    'M_UIIconPixel32', destination, unreal.Material, unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided', True)

def node(kind):
    return lib.create_material_expression(material, kind)

def scalar(name, value):
    result = node(unreal.MaterialExpressionScalarParameter)
    result.set_editor_property('parameter_name', name)
    result.set_editor_property('default_value', value)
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
# Measured occupied 32px sample centers, fitted inside the diamond with a
# three-percent margin. Long diagonal weapons need more inset than a fire fan.
# A fit changes presentation only; the original source remains untouched.
diamond_fits = [.720, .626, .655, .655, .626, .600, .576, .686, .600, .655, .576, .600, 1., 1., 1., 1.]
cell_u, cell_v, diamond = scalar('CellU', 0), scalar('CellV', 0), scalar('Diamond', 0)
cell_span, square_fit = scalar('CellSpan', .25), scalar('SquareFit', 1)
fit_cases = ' '.join(f'if(cell=={i})fit={value:.3f};' for i, value in enumerate(diamond_fits))
fit = custom('int cell=(int)round(U*4)+(int)round(V*4)*4; float fit=1; ' + fit_cases + ' return lerp(SquareFit,fit,Diamond);',
    {'U': (cell_u, ''), 'V': (cell_v, ''), 'Diamond': (diamond, ''), 'SquareFit': (square_fit, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
local_uv = custom('return (UV-.5)/Fit+.5;', {'UV': (uv, ''), 'Fit': (fit, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
# Cell-center quantization never reaches a neighboring cell, including UV=1.
mapped = custom('float2 q=(min(floor(saturate(UV)*32),31)+.5)/32; return float2(U,V)+q*Span;',
    {'UV': (local_uv, ''), 'U': (cell_u, ''), 'V': (cell_v, ''), 'Span': (cell_span, '')},
    unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample = node(unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name', 'AtlasTexture')
sample.set_editor_property('texture', texture)
lib.connect_material_expressions(mapped, '', sample, 'UVs')
tint = node(unreal.MaterialExpressionVectorParameter)
tint.set_editor_property('parameter_name', 'Tint')
tint.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
desaturate = node(unreal.MaterialExpressionDesaturation)
lib.connect_material_expressions(sample, '', desaturate, '')
lib.connect_material_expressions(scalar('Grayscale', 0), '', desaturate, 'Fraction')
# Canvas material tiles write directly to the display target, unlike DrawTexture
# which performs this output transfer itself. Restore sampled sRGB colors after
# linear tint/desaturation; never change the source atlas or world materials.
color = custom('float3 rgbLinear=saturate(Color*Tint); return min(rgbLinear*12.92,pow(max(rgbLinear,0.00313067),1.0/2.4)*1.055-.055);',
    {'Color': (desaturate, ''), 'Tint': (tint, 'RGB')},
    unreal.CustomMaterialOutputType.CMOT_FLOAT3)
alpha = custom('float2 p=(min(floor(saturate(UV)*32),31)+.5)/32; float mask=abs(p.x-.5)+abs(p.y-.5)<=.48?1:0; float inside=Local.x>=0&&Local.x<=1&&Local.y>=0&&Local.y<=1?1:0; return (A>Threshold?A:0)*Tint*inside*lerp(1,mask,Diamond);',
    {'A': (sample, 'A'), 'Tint': (tint, 'A'), 'UV': (uv, ''), 'Local': (local_uv, ''), 'Diamond': (diamond, ''), 'Threshold': (scalar('AlphaThreshold', 0), '')},
    unreal.CustomMaterialOutputType.CMOT_FLOAT1)
lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(material)
lib.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)
assert hashlib.sha256(source.read_bytes()).hexdigest() == before
(root / 'Saved/PowerIconSamplingImport.json').write_text(json.dumps({
    'source_sha256': before, 'source_unchanged': True, 'effective_cell_grid': [32, 32],
    'cells': 16, 'diamond_mask': True, 'diamond_glyph_fits': diamond_fits,
    'grayscale_quest_state': True, 'canvas_output_transfer': 'linear_to_srgb',
    'material': material.get_path_name()}, indent=2))
unreal.log('POWER ICON SAMPLING IMPORT COMPLETE')
