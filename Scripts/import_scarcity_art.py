"""Import unchanged original sources; enforce the new-item 32px world budget."""
from pathlib import Path
import hashlib, json, unreal

root = Path(unreal.Paths.project_dir()).resolve()
destination = '/Game/Art/Scarcity'
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(destination)
report = {}
for name, filename in [('EquipmentIcons','EquipmentIcons-Pixel.png'),('AmbrosialSpring','AmbrosialSpring.png')]:
    source = root/'ArtSource/Scarcity'/filename
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = 'T_'+name
    task.automated = task.save = task.replace_existing = True
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(destination+'/T_'+name)
    assert texture
    for key, value in {
        'filter': unreal.TextureFilter.TF_NEAREST,
        'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        'srgb': True, 'never_stream': True,
        'address_x': unreal.TextureAddress.TA_CLAMP, 'address_y': unreal.TextureAddress.TA_CLAMP,
    }.items(): texture.set_editor_property(key,value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    report[name]={'source':str(source),'sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'asset':texture.get_path_name()}

material = unreal.load_asset(destination+'/M_ItemPixel32') or tools.create_asset('M_ItemPixel32',destination,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided',True)
def node(kind): return lib.create_material_expression(material,kind)
def scalar(name,value):
    n=node(unreal.MaterialExpressionScalarParameter); n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value);return n
def custom(code,inputs,output):
    n=node(unreal.MaterialExpressionCustom); pins=[]
    for name in inputs:
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',output)
    for name,(expr,pin) in inputs.items(): assert lib.connect_material_expressions(expr,pin,n,name)
    return n
uv=node(unreal.MaterialExpressionTextureCoordinate)
local=custom('return (UV-.5)/Fit+.5;',{'UV':(uv,''),'Fit':(scalar('Fit',.76),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
mapped=custom('float2 q=(min(floor(saturate(UV)*Grid),Grid-1)+.5)/Grid;return float2(U,V)+q*float2(W,H);',
    {'UV':(local,''),'Grid':(scalar('Grid',32),''),'U':(scalar('UOffset',0),''),'V':(scalar('VOffset',0),''),'W':(scalar('UScale',.25),''),'H':(scalar('VScale',.25),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample=node(unreal.MaterialExpressionTextureSampleParameter2D);sample.set_editor_property('parameter_name','AtlasTexture');sample.set_editor_property('texture',unreal.load_asset(destination+'/T_EquipmentIcons'))
lib.connect_material_expressions(mapped,'',sample,'UVs')
tint=node(unreal.MaterialExpressionVectorParameter);tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
color=custom('return Color*Tint;',{'Color':(sample,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
# Preserve the existing scenery receiver rather than approximating its lighting.
# Equipment opts out; the spring opts in through LightingReceive.
reference=unreal.load_asset('/Game/Art/Environment/M_EnvironmentSprite')
receiver=lib.get_material_property_input_node(reference,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert receiver and receiver.get_editor_property('desc')=='StyxLightingOutput'
collection=unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting');assert collection
def lighting_parameter(name):
    n=node(unreal.MaterialExpressionCollectionParameter);n.set_editor_property('collection',collection);n.set_editor_property('parameter_name',name);return n
inputs={'Base':(color,''),'Position':(node(unreal.MaterialExpressionWorldPosition),''),'Enabled':(lighting_parameter('LightingEnabled'),''),'Receive':(scalar('LightingReceive',0),'')}
for index in range(sum(str(v.get_editor_property('parameter_name')).startswith('LightPosition') for v in collection.get_editor_property('vector_parameters'))):
    inputs[f'P{index}']=(lighting_parameter(f'LightPosition{index}'),'')
    inputs[f'C{index}']=(lighting_parameter(f'LightColor{index}'),'')
color=custom(receiver.get_editor_property('code'),inputs,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
color.set_editor_property('desc','StyxLightingOutput')
alpha=custom('return (A>.08?A:0)*Tint*(UV.x>=0&&UV.x<=1&&UV.y>=0&&UV.y<=1?1:0);',{'A':(sample,'A'),'Tint':(tint,'A'),'UV':(local,'')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR);lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(material);lib.recompile_material(material);unreal.EditorAssetLibrary.save_loaded_asset(material)
report['presentation']={'equipment_grid':[32,32],'equipment_fit':.76,'source_preserved':True,'ui_material':'/Game/Art/Mastery/M_UIIconPixel32','world_material':material.get_path_name(),'lighting_reference':reference.get_path_name(),'alpha_threshold':.08}

# The menu and edge marker share the prop's 64px crop, without lighting or a
# square stretch. Canvas tiles require the same output transfer as UIIconPixel32.
material = unreal.load_asset(destination+'/M_UISpringPixel64') or tools.create_asset('M_UISpringPixel64',destination,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided',True)
uv=node(unreal.MaterialExpressionTextureCoordinate)
mapped=custom('float2 q=(min(floor(saturate(UV)*64),63)+.5)/64;return float2(U,V)+q*float2(W,H);',
    {'UV':(uv,''),'U':(scalar('UOffset',266/1254),''),'V':(scalar('VOffset',305/1254),''),'W':(scalar('UScale',724/1254),''),'H':(scalar('VScale',790/1254),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample=node(unreal.MaterialExpressionTextureSampleParameter2D);sample.set_editor_property('parameter_name','AtlasTexture');sample.set_editor_property('texture',unreal.load_asset(destination+'/T_AmbrosialSpring'))
lib.connect_material_expressions(mapped,'',sample,'UVs')
tint=node(unreal.MaterialExpressionVectorParameter);tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
color=custom('float3 rgbLinear=saturate(Color*Tint);return min(rgbLinear*12.92,pow(max(rgbLinear,0.00313067),1.0/2.4)*1.055-.055);',
    {'Color':(sample,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
alpha=custom('return (A>.08?A:0)*Tint;',{'A':(sample,'A'),'Tint':(tint,'A')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR);lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(material);lib.recompile_material(material);unreal.EditorAssetLibrary.save_loaded_asset(material)
report['spring_ui']={'material':material.get_path_name(),'grid':[64,64],'crop_pixels':[266,305,724,790],'preserve_aspect':724/790,'alpha_threshold':.08,'canvas_output_transfer':'linear_to_srgb','source_preserved':True}
(root/'Saved/ScarcityArtImport.json').write_text(json.dumps(report,indent=2))
unreal.log('SCARCITY ART IMPORT COMPLETE')
