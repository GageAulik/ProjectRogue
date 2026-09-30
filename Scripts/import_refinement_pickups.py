"""Build code-native pickup beams and a 64px Spring marker silhouette stroke."""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
source = root / 'ArtSource/Scarcity/AmbrosialSpring.png'
before = hashlib.sha256(source.read_bytes()).hexdigest()
destination = '/Game/Art/Scarcity'
texture = unreal.load_asset(destination + '/T_AmbrosialSpring')
assert texture, 'Import the existing Scarcity artwork first'
lib = unreal.MaterialEditingLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()


def material_asset(name):
    result = unreal.load_asset(destination + '/' + name) or assets.create_asset(
        name, destination, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(result)
    result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    result.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    result.set_editor_property('two_sided', True)
    return result


def node(kind):
    return lib.create_material_expression(material, kind)


def vector(name, value):
    result = node(unreal.MaterialExpressionVectorParameter)
    result.set_editor_property('parameter_name', name)
    result.set_editor_property('default_value', unreal.LinearColor(*value))
    return result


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


def save():
    lib.layout_material_expressions(material)
    lib.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)


material = material_asset('M_SpringMarkerOutline')
uv = node(unreal.MaterialExpressionTextureCoordinate)
step = vector('Step', (.03, .03, 0, 0))
local = custom('return UV*(1+Step.xy*2)-Step.xy;',
               {'UV': (uv, ''), 'Step': (step, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
samples = {}
for y in range(-1, 2):
    for x in range(-1, 2):
        offset = custom(f'return UV+Step.xy*float2({x},{y});',
                        {'UV': (local, ''), 'Step': (step, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        # Exactly the existing SpringIcon crop, sample centers and alpha cutoff.
        # Outside the icon must be transparent instead of clamping its edge.
        coords = custom('float2 q=(min(floor(saturate(UV)*64),63)+.5)/64; '
                        'return float2(266.0,305.0)/1254.0+q*float2(724.0,790.0)/1254.0;',
                        {'UV': (offset, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        sample = node(unreal.MaterialExpressionTextureSampleParameter2D)
        sample.set_editor_property('parameter_name', 'AtlasTexture')
        sample.set_editor_property('texture', texture)
        assert lib.connect_material_expressions(coords, '', sample, 'UVs')
        alpha = custom('return UV.x>=0&&UV.x<=1&&UV.y>=0&&UV.y<=1&&A>.08?A:0;',
                       {'UV': (offset, ''), 'A': (sample, 'A')}, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        samples['A' + str(len(samples))] = (alpha, '')
alpha = custom('float edge=max(max(max(A0,A1),max(A2,A3)),max(max(A5,A6),max(A7,A8))); '
               'return A4>0?0:edge*Opacity;', dict(samples, Opacity=(scalar('Opacity', 1), '')),
               unreal.CustomMaterialOutputType.CMOT_FLOAT1)
color = vector('StrokeColor', (1, .84, .06, 1))
assert lib.connect_material_property(color, 'RGB', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
save()

material = material_asset('M_EquipmentPickupBeam')
uv = node(unreal.MaterialExpressionTextureCoordinate)
tint = vector('Tint', (1, 1, 1, 1))
# 24x132 world units on an 8x44 grid: equal 3-unit square pixels. No glow,
# animation, texture, actor or per-frame material updates. The bottom meets
# the pickup ground anchor; stepped shoulders narrow toward the top.
alpha = custom('float2 p=min(floor(saturate(UV)*float2(8,44)),float2(7,43)); '
               'float band=floor(p.y/8); float a=0; '
               'if(p.x==3||p.x==4)a=.14+.045*band; '
               'if((p.x==2||p.x==5)&&p.y>=12)a=.065+.015*band; '
               'if((p.x==1||p.x==6)&&p.y>=36)a=.08; '
               'if(p.y<3&&(p.x!=3&&p.x!=4))a=0; return a*Opacity;',
               {'UV': (uv, ''), 'Opacity': (tint, 'A')}, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_property(tint, 'RGB', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
save()
assert hashlib.sha256(source.read_bytes()).hexdigest() == before
(root / 'Saved/RefinementPickupImport.json').write_text(json.dumps({
    'spring_source_sha256': before, 'source_unchanged': True,
    'spring_outline': destination + '/M_SpringMarkerOutline',
    'spring_grid': [64, 64], 'spring_alpha_threshold': .08,
    'spring_stroke_rgb': [1, .84, .06], 'spring_rgb_draw': 'Existing M_UISpringPixel64 unchanged',
    'equipment_beam': destination + '/M_EquipmentPickupBeam',
    'beam_grid': [8, 44], 'beam_world_dimensions': [24, 132],
    'beam_color_parameter': 'Tint = existing URogueProgression::RarityColor',
    'beam_max_alpha': .365, 'beam_raster_assets': 0,
}, indent=2))
unreal.log('REFINEMENT PICKUP IMPORT COMPLETE')
