"""Import unchanged generated host-pass artwork and coarse projectile sampling."""
from pathlib import Path
import hashlib, json, runpy, unreal

root = Path(unreal.Paths.project_dir()).resolve()
destination = '/Game/Art/Host'
tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(destination)
report = {}
for name in ('HelmIcons', 'BasicProjectiles'):
    source = root / 'ArtSource/Host' / (name + '.png')
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = 'T_' + name
    task.automated = task.save = task.replace_existing = True
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(destination + '/T_' + name)
    assert texture
    for key, value in {
        'filter': unreal.TextureFilter.TF_NEAREST,
        'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        'srgb': True, 'never_stream': True,
        'address_x': unreal.TextureAddress.TA_CLAMP, 'address_y': unreal.TextureAddress.TA_CLAMP,
    }.items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    report[name] = {'sha256': hashlib.sha256(source.read_bytes()).hexdigest(), 'asset': texture.get_path_name()}

lib = unreal.MaterialEditingLibrary
material = unreal.load_asset(destination + '/M_BasicProjectiles') or tools.create_asset(
    'M_BasicProjectiles', destination, unreal.Material, unreal.MaterialFactoryNew())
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
        pin = unreal.CustomInput(); pin.set_editor_property('input_name', name); pins.append(pin)
    result.set_editor_property('inputs', pins)
    result.set_editor_property('code', code)
    result.set_editor_property('output_type', output)
    for name, (expression, pin) in inputs.items():
        assert lib.connect_material_expressions(expression, pin, result, name)
    return result

uv = node(unreal.MaterialExpressionTextureCoordinate)
mapped = custom('float2 grid=float2(64,GridY); float2 q=(min(floor(saturate(UV)*grid),grid-1)+.5)/grid; return float2(U,V)+q*float2(W,H);',
    {'UV': (uv,''), 'U': (scalar('UOffset',0),''), 'V': (scalar('VOffset',0),''),
     'W': (scalar('UScale',1),''), 'H': (scalar('VScale',1),''), 'GridY': (scalar('GridY',16),'')},
    unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample = node(unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name','AtlasTexture')
sample.set_editor_property('texture',unreal.load_asset(destination+'/T_BasicProjectiles'))
lib.connect_material_expressions(mapped,'',sample,'UVs')
tint = node(unreal.MaterialExpressionVectorParameter)
tint.set_editor_property('parameter_name','Tint')
tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
color = custom('return Color*Tint;',{'Color':(sample,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
alpha = custom('return (A>=.25?1:0)*Tint;',{'A':(sample,'A'),'Tint':(tint,'A')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(material)
lib.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)
runpy.run_path(str(root/'Scripts/import_power_icon_sampling.py'),run_name='__main__')
(root/'Saved/HostArtImport.json').write_text(json.dumps(report,indent=2))
unreal.log('HOST ART IMPORT COMPLETE')
