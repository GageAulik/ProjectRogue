"""Import original atlases unchanged, with crisp sampling and scenery lighting parity."""
from pathlib import Path
import hashlib,json,unreal
root=Path(unreal.Paths.project_dir()).resolve();dest='/Game/Art/Crossroads'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(dest)
report={}
for name,grid in [('MenuAtlas',(640,800)),('WorldAtlas',(288,96))]:
 source=root/'ArtSource/Crossroads'/f'{name}.png';digest=hashlib.sha256(source.read_bytes()).hexdigest()
 task=unreal.AssetImportTask();task.filename=str(source);task.destination_path=dest;task.destination_name='T_'+name
 task.automated=True;task.save=True;task.replace_existing=True;tools.import_asset_tasks([task])
 texture=unreal.load_asset(dest+'/T_'+name);assert texture
 for k,v in {'filter':unreal.TextureFilter.TF_NEAREST,'mip_gen_settings':unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
   'compression_settings':unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,'srgb':True,'never_stream':True,
   'address_x':unreal.TextureAddress.TA_CLAMP,'address_y':unreal.TextureAddress.TA_CLAMP}.items():texture.set_editor_property(k,v)
 unreal.EditorAssetLibrary.save_loaded_asset(texture)
 m=unreal.load_asset(dest+'/M_'+name) or tools.create_asset('M_'+name,dest,unreal.Material,unreal.MaterialFactoryNew())
 lib.delete_all_material_expressions(m);m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
 m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT);m.set_editor_property('two_sided',True)
 if name=='WorldAtlas':m.set_editor_property('disable_depth_test',False)
 def node(c):return lib.create_material_expression(m,c)
 def scalar(n,v):
  x=node(unreal.MaterialExpressionScalarParameter);x.set_editor_property('parameter_name',n);x.set_editor_property('default_value',v);return x
 def custom(code,inputs,kind):
  x=node(unreal.MaterialExpressionCustom);pins=[]
  for n in inputs:
   p=unreal.CustomInput();p.set_editor_property('input_name',n);pins.append(p)
  x.set_editor_property('inputs',pins);x.set_editor_property('code',code);x.set_editor_property('output_type',kind)
  for n,(a,out) in inputs.items():assert lib.connect_material_expressions(a,out,x,n)
  return x
 uv=node(unreal.MaterialExpressionTextureCoordinate)
 mapped=custom(f'return (floor((UV*float2(SU,SV)+float2(OU,OV))*float2({grid[0]},{grid[1]}))+.5)/float2({grid[0]},{grid[1]});',
  {'UV':(uv,''),'SU':(scalar('UScale',1),''),'SV':(scalar('VScale',1),''),'OU':(scalar('UOffset',0),''),'OV':(scalar('VOffset',0),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
 sample=node(unreal.MaterialExpressionTextureSampleParameter2D);sample.set_editor_property('parameter_name','AtlasTexture');sample.set_editor_property('texture',texture)
 lib.connect_material_expressions(mapped,'',sample,'UVs')
 tint=node(unreal.MaterialExpressionVectorParameter);tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
 color=custom('return Color*Tint;',{'Color':(sample,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
 alpha=custom('return A<.08?0:A*Tint;',{'A':(sample,'A'),'Tint':(tint,'A')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
 if name=='WorldAtlas':
  # Reuse the currently approved scenery receiver, rather than maintaining a
  # second copy of its ambient, falloff, cap and additive-light tuning. Keep the
  # world prop's own coarse atlas sample and alpha as the receiver's input.
  reference=unreal.load_asset('/Game/Art/Environment/M_EnvironmentSprite');assert reference
  receiver=lib.get_material_property_input_node(reference,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
  assert receiver and receiver.get_editor_property('desc')=='StyxLightingOutput','Import the approved environment lighting before Crossroads props'
  collection=unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting');assert collection
  def lighting_parameter(parameter_name):
   expression=node(unreal.MaterialExpressionCollectionParameter)
   expression.set_editor_property('collection',collection);expression.set_editor_property('parameter_name',parameter_name)
   return expression
  position=node(unreal.MaterialExpressionWorldPosition)
  inputs={'Base':(color,''),'Position':(position,''),'Enabled':(lighting_parameter('LightingEnabled'),''),'Receive':(scalar('LightingReceive',1),'')}
  for index in range(sum(str(v.get_editor_property('parameter_name')).startswith('LightPosition') for v in collection.get_editor_property('vector_parameters'))):
   inputs[f'P{index}']=(lighting_parameter(f'LightPosition{index}'),'')
   inputs[f'C{index}']=(lighting_parameter(f'LightColor{index}'),'')
  color=custom(receiver.get_editor_property('code'),inputs,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
  color.set_editor_property('desc','StyxLightingOutput')
 lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR);lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
 lib.layout_material_expressions(m);lib.recompile_material(m);unreal.EditorAssetLibrary.save_loaded_asset(m)
 assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
 report[name]={'sha256':digest,'source_unchanged':True,'sampling_grid':grid,'material':m.get_path_name()}
 if name=='WorldAtlas':report[name]['lighting_reference']=reference.get_path_name()
(root/'Saved/CrossroadsImport.json').write_text(json.dumps(report,indent=2))
unreal.log('CROSSROADS IMPORT COMPLETE')
