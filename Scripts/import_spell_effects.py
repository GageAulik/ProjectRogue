"""Import the approved spell atlas unchanged and author crisp animated sampling."""
from pathlib import Path
import hashlib, json, unreal
root=Path(unreal.Paths.project_dir()).resolve()
destination='/Game/Art/SpellEffects'
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(destination)
source=root/'ArtSource/SpellEffects/SpellEffects.png'
digest=hashlib.sha256(source.read_bytes()).hexdigest()
task=unreal.AssetImportTask()
task.filename=str(source);task.destination_path=destination;task.destination_name='T_SpellEffects'
task.automated=task.save=task.replace_existing=True
tools.import_asset_tasks([task])
texture=unreal.load_asset(destination+'/T_SpellEffects')
assert texture
for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
    address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():
    texture.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
fault_task=unreal.AssetImportTask()
fault_task.filename=str(root/'ArtSource/SpellEffects/FaultLine-v2.png')
fault_task.destination_path=destination;fault_task.destination_name='T_FaultLine'
fault_task.automated=fault_task.save=fault_task.replace_existing=True
tools.import_asset_tasks([fault_task])
fault=unreal.load_asset(destination+'/T_FaultLine');assert fault
for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
    address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():fault.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(fault)
cinder_task=unreal.AssetImportTask()
cinder_task.filename=str(root/'ArtSource/SpellEffects/CinderTrail-v2.png')
cinder_task.destination_path=destination;cinder_task.destination_name='T_CinderTrail'
cinder_task.automated=cinder_task.save=cinder_task.replace_existing=True
tools.import_asset_tasks([cinder_task])
cinder=unreal.load_asset(destination+'/T_CinderTrail');assert cinder
for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
    address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():cinder.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(cinder)
ember_source=root/'ArtSource/SpellEffects/EmberFan-Animation.png'
ember_digest=hashlib.sha256(ember_source.read_bytes()).hexdigest()
ember_task=unreal.AssetImportTask()
ember_task.filename=str(ember_source);ember_task.destination_path=destination;ember_task.destination_name='T_EmberFan'
ember_task.automated=ember_task.save=ember_task.replace_existing=True
tools.import_asset_tasks([ember_task])
ember=unreal.load_asset(destination+'/T_EmberFan');assert ember
for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
    address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():ember.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(ember)
moon_source=root/'ArtSource/SpellEffects/MoonScythe.png'
moon_digest=hashlib.sha256(moon_source.read_bytes()).hexdigest()
moon_task=unreal.AssetImportTask()
moon_task.filename=str(moon_source);moon_task.destination_path=destination;moon_task.destination_name='T_MoonScythe'
moon_task.automated=moon_task.save=moon_task.replace_existing=True
tools.import_asset_tasks([moon_task])
moon=unreal.load_asset(destination+'/T_MoonScythe');assert moon
for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
    address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():moon.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(moon)
moon_animation_source=root/'ArtSource/SpellEffects/MoonScythe-Animation.png'
moon_animation_digest=hashlib.sha256(moon_animation_source.read_bytes()).hexdigest()
moon_animation_task=unreal.AssetImportTask()
moon_animation_task.filename=str(moon_animation_source);moon_animation_task.destination_path=destination;moon_animation_task.destination_name='T_MoonScytheAnimation'
moon_animation_task.automated=moon_animation_task.save=moon_animation_task.replace_existing=True
tools.import_asset_tasks([moon_animation_task])
moon_animation=unreal.load_asset(destination+'/T_MoonScytheAnimation');assert moon_animation
for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
    address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():moon_animation.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(moon_animation)
mat=unreal.load_asset(destination+'/M_SpellEffects') or tools.create_asset('M_SpellEffects',destination,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('two_sided',True)
mat.set_editor_property('disable_depth_test',False)
def node(kind):return lib.create_material_expression(mat,kind)
def scalar(name,value):
    result=node(unreal.MaterialExpressionScalarParameter)
    result.set_editor_property('parameter_name',name);result.set_editor_property('default_value',value)
    return result
def custom(code,inputs,output):
    result=node(unreal.MaterialExpressionCustom)
    pins=[]
    for name in inputs:
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
    result.set_editor_property('inputs',pins);result.set_editor_property('code',code);result.set_editor_property('output_type',output)
    for name,(expression,pin) in inputs.items():assert lib.connect_material_expressions(expression,pin,result,name)
    return result
uv=node(unreal.MaterialExpressionTextureCoordinate)
params={name:scalar(name,value) for name,value in dict(UOffset=0.,VOffset=0.,UScale=.25,VScale=.5,Style=0.,Phase=0.,Progress=0.,Reveal=1.).items()}
# The fixed local grid is coarser than the source and all samples stay in their own crop.
# The corrected fissure is authored on +X and revealed unchanged; never shear its shape.
mapped=custom("""
float2 grid=Style>1.5 && Style<2.5?float2(128,40):Style>2.5 && Style<3.5?float2(160,160):float2(80,80);
float2 p=(min(floor(saturate(UV)*grid),grid-1)+.5)/grid;
if(Style>1.5 && Style<2.5) {
    p.x*=Reveal;
}
if((Style>.5 && Style<1.5)||Style>6.5 && Style<7.5) {
    p.x+=sin(floor(Phase*10)*1.7+p.y*11)*.012*(1-p.y);
}
if(Style>4.5 && Style<5.5) {
    // Independent frond/petal motion, strongest above the planted base. All
    // movement lands on the same coarse grid, including the silhouette.
    float t=floor(Phase*10)/10;
    float plant=saturate((.90-p.y)*1.5);
    p.x+=sin(t*4.8+p.y*12+p.x*9)*.030*plant;
    p.y+=sin(t*3.7+p.x*15)*.015*plant;
    p=(floor(p*grid)+.5)/grid;
}
return float2(UOffset,VOffset)+clamp(p,.006,.994)*float2(UScale,VScale);
""",{'UV':(uv,''),**{name:(params[name],'') for name in ('UOffset','VOffset','UScale','VScale','Style','Phase','Reveal')}},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample=node(unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name','AtlasTexture');sample.set_editor_property('texture',texture)
lib.connect_material_expressions(mapped,'',sample,'UVs')
tint=node(unreal.MaterialExpressionVectorParameter)
tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
color=custom("""
float strength=1;
if(Style>.5 && Style<1.5 || Style>6.5 && Style<7.5)strength=.90+.10*sin(floor(Phase*10)*1.9);
if(Style>7.5)return float3(.30,.68,.85);
float2 p=(floor(saturate(UV)*float2(128,80))+.5)/float2(128,80);
float t=floor(Phase*12)/12;
if(Style>1.5 && Style<2.5) {
    // Only the dark interior becomes molten; retain the original stone rim,
    // branching silhouette and alpha. Reveal samples the original long axis.
    p.x*=Reveal;
    float cleft=(1-smoothstep(.012,.055,max(Color.r,max(Color.g,Color.b))))*(1-smoothstep(.22,.40,abs(p.y-.51)));
    float flow=.5+.5*sin(p.x*34-t*8+sin(p.y*19+t*3));
    float3 lava=lerp(float3(.65,.035,.002),float3(1,.26,.012),step(.30,flow));
    lava=lerp(lava,float3(1,.64,.10),step(.83,flow));
    return lerp(Color,lava,cleft*.94)*Tint;
}
if(Style>4.5 && Style<5.5) {
    float spores=0;
    [unroll] for(int i=0;i<4;i++) {
        float life=frac(t*.33+i*.271);
        float2 center=float2(.22+i*.18+.025*sin(t*2+i*3),.65-life*.52);
        float2 d=abs(p-center);
        spores=max(spores,step(max(d.x,d.y),.0125)*sin(life*3.14159));
    }
    float petals=step(Color.g*1.5,Color.r)*step(Color.g*1.2,Color.b);
    float pulse=.84+.16*sin(t*5+p.x*17);
    float3 living=Color*lerp(.92+.08*sin(t*3+p.y*14),pulse,petals);
    return lerp(living,float3(.40,.66,.055),saturate(spores*1.5))*Tint;
}
return Color*Tint*strength;
""",{'Color':(sample,'RGB'),'Tint':(tint,'RGB'),'UV':(uv,''),'Style':(params['Style'],''),'Phase':(params['Phase'],''),'Reveal':(params['Reveal'],'')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
alpha=custom("""
float2 p=(min(floor(saturate(UV)*80),79)+.5)/80;
if(Style>7.5) {
    float r=length(p-.5);
    float rim=step(.455,r)*step(r,.48);
    return Tint*(rim*.40+step(r,.455)*.055)*(.75+.25*Progress);
}
// Remove almost-transparent generated edge dust; retain smooth dissolve through runtime Tint.
float result=A*step(Style<.5 || Style>3.5 && Style<4.5?.55:.38,A);
if(Style>1.5 && Style<2.5)result*=step(p.x,.998);
if(Style>5.5 && Style<6.5)result*=step(1-saturate(Progress*4+.25),p.y);
if(Style>4.5 && Style<5.5) {
    float2 q=(floor(saturate(UV)*float2(128,80))+.5)/float2(128,80);
    float t=floor(Phase*12)/12;
    [unroll] for(int i=0;i<4;i++) {
        float life=frac(t*.33+i*.271);
        float2 center=float2(.22+i*.18+.025*sin(t*2+i*3),.65-life*.52);
        float2 d=abs(q-center);
        result=max(result,step(max(d.x,d.y),.0125)*sin(life*3.14159)*.7);
    }
}
return result*Tint;
""",{'A':(sample,'A'),'Tint':(tint,'A'),'UV':(uv,''),'Style':(params['Style'],''),'Progress':(params['Progress'],''),'Phase':(params['Phase'],'')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(mat);lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
assert hashlib.sha256(ember_source.read_bytes()).hexdigest()==ember_digest
assert hashlib.sha256(moon_source.read_bytes()).hexdigest()==moon_digest
assert hashlib.sha256(moon_animation_source.read_bytes()).hexdigest()==moon_animation_digest
(root/'Saved/SpellEffectsImport.json').write_text(json.dumps(dict(source_sha256=digest,source_unchanged=True,texture=texture.get_path_name(),material=mat.get_path_name(),sampling_grid=80),indent=2))
unreal.log('SPELL EFFECTS IMPORT COMPLETE')
(root/'Saved/EmberAnimationImport.json').write_text(json.dumps(dict(source_sha256=ember_digest,source_unchanged=True,texture=ember.get_path_name(),frames=6,columns=3,rows=2),indent=2))
(root/'Saved/MoonScytheImport.json').write_text(json.dumps(dict(source_sha256=moon_digest,source_unchanged=True,texture=moon.get_path_name(),crop_pixels=[224,232,1112,560],role='preserved reference and static fallback; drawn frames are in T_MoonScytheAnimation'),indent=2))
(root/'Saved/MoonScytheAnimationImport.json').write_text(json.dumps(dict(source_sha256=moon_animation_digest,source_unchanged=True,texture=moon_animation.get_path_name(),frames=8,columns=4,rows=2,crop_size=[360,308],top_row_crop_origin=[12,134],bottom_row_crop_origin=[12,102],animation='authored counterclockwise arc frames on a fixed visual plane; no sprite rotation'),indent=2))
