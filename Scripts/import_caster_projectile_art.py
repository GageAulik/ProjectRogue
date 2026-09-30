"""Import the unchanged ember-bolt sheet and enforce a native 32x16 detail budget."""
from pathlib import Path
import hashlib, json, unreal

root=Path(unreal.Paths.project_dir()).resolve()
destination='/Game/Art/CasterProjectile'
source=root/'ArtSource/CasterProjectile/EmberBolt.png'
tools=unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(destination)
task=unreal.AssetImportTask()
task.filename=str(source);task.destination_path=destination;task.destination_name='T_EmberBolt'
task.automated=task.save=task.replace_existing=True
tools.import_asset_tasks([task])
texture=unreal.load_asset(destination+'/T_EmberBolt')
assert texture
for key,value in {
    'filter':unreal.TextureFilter.TF_NEAREST,
    'mip_gen_settings':unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    'compression_settings':unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
    'srgb':True,'never_stream':True,
    'address_x':unreal.TextureAddress.TA_CLAMP,'address_y':unreal.TextureAddress.TA_CLAMP,
}.items():texture.set_editor_property(key,value)
unreal.EditorAssetLibrary.save_loaded_asset(texture)
lib=unreal.MaterialEditingLibrary
material=unreal.load_asset(destination+'/M_EmberBolt') or tools.create_asset('M_EmberBolt',destination,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided',True)
def node(kind):return lib.create_material_expression(material,kind)
def scalar(name,value):
    n=node(unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value)
    return n
def custom(code,inputs,output):
    n=node(unreal.MaterialExpressionCustom);pins=[]
    for name in inputs:
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',output)
    for name,(expression,pin) in inputs.items():assert lib.connect_material_expressions(expression,pin,n,name)
    return n
uv=node(unreal.MaterialExpressionTextureCoordinate)
mapped=custom('float2 grid=float2(32,16); float2 q=(min(floor(saturate(UV)*grid),grid-1)+.5)/grid; return float2(U,V)+q*float2(W,H);',
    {'UV':(uv,''),'U':(scalar('UOffset',400/1254),''),'V':(scalar('VOffset',129/1254),''),
     'W':(scalar('UScale',448/1254),''),'H':(scalar('VScale',224/1254),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample=node(unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name','AtlasTexture');sample.set_editor_property('texture',texture)
lib.connect_material_expressions(mapped,'',sample,'UVs')
tint=node(unreal.MaterialExpressionVectorParameter)
tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
color=custom('return Color*Tint;',{'Color':(sample,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
alpha=custom('return (A>.08?1:0)*Tint;',{'A':(sample,'A'),'Tint':(tint,'A')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(material);lib.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)
report={'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'texture':texture.get_path_name(),
        'material':material.get_path_name(),'effective_grid':[32,16],'source_dimensions':[1254,1254],
        'measured_crops':[[400,y-112,848,y+112] for y in (241,530,812,1081)],
        'core_anchors':[[749,y] for y in (241,530,812,1081)],'frame_rate':10,
        'world_size':[448/6,224/6],'collision_radius_unchanged':16,'alpha_cutoff':.08}
(root/'Saved/CasterProjectileArtImport.json').write_text(json.dumps(report,indent=2))
unreal.log('CASTER PROJECTILE ART IMPORT COMPLETE')
