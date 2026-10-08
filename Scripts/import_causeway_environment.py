"""Causeway-only coarse materials. Preserve generated source and earlier maps.

Run with UnrealEditor-Cmd -run=pythonscript -script=<this file>.
The source tile is sampled on a strict 64-cell grid; no source image is edited.
"""
from pathlib import Path
import hashlib
import json
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
DEST = '/Game/Art/MourningCauseway/Environment'
SOURCE = ROOT / 'ArtSource/MourningCauseway/Environment/CausewayStone.png'
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
block_path = DEST + '/SM_CausewayBlock'
if not unreal.EditorAssetLibrary.does_asset_exist(block_path):
    block = unreal.EditorAssetLibrary.duplicate_asset('/Engine/BasicShapes/Cube', block_path)
    assert block, 'Retain the native block under the always-cooked art directory'
    assert unreal.EditorAssetLibrary.save_loaded_asset(block)
assert SOURCE.exists(), SOURCE
task = unreal.AssetImportTask()
task.filename = str(SOURCE)
task.destination_path = DEST
task.destination_name = 'T_CausewayStone'
task.automated = task.save = task.replace_existing = True
tools.import_asset_tasks([task])
stone = unreal.load_asset(DEST + '/T_CausewayStone')
assert stone
for key, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        srgb=True, never_stream=True,
        address_x=unreal.TextureAddress.TA_MIRROR,
        address_y=unreal.TextureAddress.TA_MIRROR).items():
    stone.set_editor_property(key, value)
assert unreal.EditorAssetLibrary.save_loaded_asset(stone)
records = []


def node(mat, cls):
    return lib.create_material_expression(mat, cls)


def vector(mat, name, value):
    n = node(mat, unreal.MaterialExpressionVectorParameter)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('default_value', unreal.LinearColor(*value))
    return n


def scalar(mat, name, value):
    n = node(mat, unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('default_value', value)
    return n


def custom(mat, code, inputs, output=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
    n = node(mat, unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        p = unreal.CustomInput()
        p.set_editor_property('input_name', name)
        pins.append(p)
    n.set_editor_property('inputs', pins)
    n.set_editor_property('code', code)
    n.set_editor_property('output_type', output)
    for name, (source, pin) in inputs.items():
        assert lib.connect_material_expressions(source, pin, n, name)
    return n


def material(name, mist=False, water=False, masonry=False):
    path = DEST + '/M_' + name
    mat = unreal.load_asset(path)
    if not mat:
        mat = tools.create_asset('M_' + name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided', True)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT if mist else unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property('disable_depth_test', False)
    if masonry:
        mat.set_editor_property('used_with_instanced_static_meshes', True)
    position = node(mat, unreal.MaterialExpressionWorldPosition)
    offset = vector(mat, 'WorldOriginOffset', (0, 0, 0, 0))
    tint = vector(mat, 'Tint', (1, 1, 1, 1))
    clock = node(mat, unreal.MaterialExpressionTime)
    inputs = {'Position': (position, ''), 'Origin': (offset, 'RGB'), 'Tint': (tint, 'RGB')}
    if water or mist:
        inputs['Clock'] = (clock, '')
        if mist:
            # World anchored, slow, broken veils. No fine noise or particle actors.
            color = tint
            alpha = custom(mat, '''
float2 p=(floor((Position.xy+Origin.xy)/8)+.5)*8;
float a=sin(p.x*.0026+p.y*.0041+Clock*.055);
float b=sin(p.x*.0052-p.y*.0018-Clock*.035);
return floor(saturate((a+b)*.4+.15)*4)/4*.20;
''', inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
            assert lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
        else:
            tex = node(mat, unreal.MaterialExpressionTextureObjectParameter)
            tex.set_editor_property('parameter_name', 'GroundTexture')
            tex.set_editor_property('texture', unreal.load_asset('/Game/Art/Environment/T_Riverbed'))
            inputs['River'] = (tex, '')
            color = custom(mat, '''
float2 p=(floor((Position.xy+Origin.xy)/6)+.5)*6;
float2 uv=p/768+float2(Clock*.0015,-Clock*.001);
uv+=(float2(sin(p.y*.009+Clock*.12),cos(p.x*.007-Clock*.1)))*.018;
uv=(floor(uv*64)+.5)/64;
float grain=dot(Texture2DSample(River,RiverSampler,uv).rgb,float3(.3,.5,.2));
float drift=sin(p.x*.002+p.y*.003+Clock*.07)*sin(p.y*.004-p.x*.001-Clock*.045);
float veins=pow(saturate(sin(p.x*.012+sin(p.y*.006)*2+Clock*.16)*sin(p.y*.013-Clock*.1)),5);
float bands=floor((drift*.5+.5)*5)/5;
return (float3(.012,.040,.041)+float3(.024,.055,.047)*bands+float3(.018,.09,.066)*veins+grain*float3(.025,.043,.033))*Tint;
''', inputs)
    else:
        tex = node(mat, unreal.MaterialExpressionTextureObjectParameter)
        tex.set_editor_property('parameter_name', 'StoneTexture')
        tex.set_editor_property('texture', stone)
        inputs['Stone'] = (tex, '')
        inputs['Scale'] = (scalar(mat, 'WorldUVScale', 1/384), '')
        if masonry:
            inputs['Normal'] = (node(mat, unreal.MaterialExpressionPixelNormalWS), '')
            code = '''
float3 p=Position+Origin;
float3 n=abs(Normal);
float2 uv=n.z>.5?p.xy:(n.x>n.y?p.yz:p.xz);
uv=(floor(uv*Scale*64)+.5)/64;
float3 c=Texture2DSample(Stone,StoneSampler,uv).rgb;
float shade=Normal.z>.5?1.06:(Normal.x<-.5?.60:(Normal.y>.5?.72:.86));
return c*Tint*shade;
'''
        else:
            code = '''
float2 p=Position.xy+Origin.xy;
float2 uv=(floor(p*Scale*64)+.5)/64;
float3 c=Texture2DSample(Stone,StoneSampler,uv).rgb;
float patch=.93+.07*sin(floor(p.x/192)*1.7+floor(p.y/192)*2.3);
// Compress small flecks without blurring the deliberately coarse pixel grid.
return lerp(c,float3(.17,.18,.18),.20)*Tint*patch*.42;
'''
        color = custom(mat, code, inputs)
    assert lib.connect_material_property(color, 'RGB' if mist else '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
    records.append(path)


material('CausewayStone')
material('CausewayMasonry', masonry=True)
material('CausewayWater', water=True)
material('CausewayMist', mist=True)
out = ROOT / 'Saved/Validation/CausewayRefinement'
out.mkdir(parents=True, exist_ok=True)
(out / 'EnvironmentImport.json').write_text(json.dumps({
    'source': str(SOURCE.relative_to(ROOT)), 'sha256': hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
    'effectiveTilePixels': 64, 'nearest': True, 'mipmaps': False,
    'sharedMaterialsChanged': False, 'materials': records
}, indent=2), encoding='utf-8')
unreal.log('CAUSEWAY ENVIRONMENT IMPORT COMPLETE')

# Preserve local-light integration when these original environment graphs are
# regenerated later. This only wraps their color output; alpha and art remain.
import runpy
runpy.run_path(str(ROOT/'Scripts/import_causeway_lighting.py'), run_name='__main__')
