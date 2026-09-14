"""Import original soul-bolt pixels unchanged; runtime UVs select its measured region."""
from pathlib import Path
import hashlib, json, unreal

root=Path(unreal.Paths.project_dir()).resolve()
source=root/'ArtSource/WardenProjectile/SoulBolt-Generated.png'
destination='/Game/Art/WardenProjectile'
digest=hashlib.sha256(source.read_bytes()).hexdigest()
unreal.EditorAssetLibrary.make_directory(destination)
task=unreal.AssetImportTask()
task.filename=str(source);task.destination_path=destination;task.destination_name='T_WardenSoulBolt'
task.automated=True;task.save=True;task.replace_existing=True
tools=unreal.AssetToolsHelpers.get_asset_tools();tools.import_asset_tasks([task])
texture=unreal.load_asset(destination+'/T_WardenSoulBolt');assert texture
for key,value in {
    'filter':unreal.TextureFilter.TF_NEAREST,
    'mip_gen_settings':unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    'compression_settings':unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
    'srgb':True,'never_stream':True,
    'address_x':unreal.TextureAddress.TA_CLAMP,'address_y':unreal.TextureAddress.TA_CLAMP,
}.items():texture.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(texture)

lib=unreal.MaterialEditingLibrary
material=unreal.load_asset(destination+'/M_WardenSoulBolt') or tools.create_asset('M_WardenSoulBolt',destination,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided',True);material.set_editor_property('disable_depth_test',False)
def node(cls):return lib.create_material_expression(material,cls)
def scalar(name,value):
    n=node(unreal.MaterialExpressionScalarParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value);return n
def connect(a,output,b,pin):assert lib.connect_material_expressions(a,output,b,pin)
def custom(code,inputs,kind):
    n=node(unreal.MaterialExpressionCustom);pins=[]
    for name in inputs:
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',kind)
    for name,(a,out) in inputs.items():connect(a,out,n,name)
    return n
uv=node(unreal.MaterialExpressionTextureCoordinate)
mapped=custom('return UV*float2(SU,SV)+float2(OU,OV);',{'UV':(uv,''),'SU':(scalar('UScale',1),''),
    'SV':(scalar('VScale',1),''),'OU':(scalar('UOffset',0),''),'OV':(scalar('VOffset',0),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample=node(unreal.MaterialExpressionTextureSampleParameter2D);sample.set_editor_property('parameter_name','AtlasTexture');sample.set_editor_property('texture',texture)
connect(mapped,'',sample,'UVs')
tint=node(unreal.MaterialExpressionVectorParameter);tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
color=custom('return Color*Tint;',{'Color':(sample,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
# Tiny generated near-zero-alpha specks are discarded at sampling, while all
# substantive source alpha remains unchanged and no diffuse halo is introduced.
alpha=custom('return A<.04?0:A*Tint;',{'A':(sample,'A'),'Tint':(tint,'A')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(material);lib.recompile_material(material)
assert unreal.EditorAssetLibrary.save_loaded_asset(material)
assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
report={'source':str(source),'sha256':digest,'texture':texture.get_path_name(),'material':material.get_path_name(),
    'source_size':[1254,1254],'region':[190,318,1164,952],'head_center':[855,634],'head_diameter_pixels':608,
    'head_diameter_world':32,'max_decorative_tail_world':20,'original_alpha_preserved':True,'filter':'nearest'}
(root/'Saved/WardenProjectileImport.json').write_text(json.dumps(report,indent=2))
unreal.log('WARDEN SOUL PROJECTILE IMPORT COMPLETE')
