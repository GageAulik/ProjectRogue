"""Import original Evolution sprites; enforce measured crops and coarse detail.

Run inside Unreal's Python commandlet. Source PNGs are immutable. ArtMeasurements
and RogueAscensionArtData.h are produced offline by measure_evolution_art.py.
"""
from pathlib import Path
import hashlib, json, unreal

root=Path(unreal.Paths.project_dir()).resolve()
measure=json.loads((root/'ArtSource/Evolutions/ArtMeasurements.json').read_text())
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.MaterialEditingLibrary
dest='/Game/Art/Evolutions';unreal.EditorAssetLibrary.make_directory(dest)
unreal.EditorAssetLibrary.make_directory('/Game/Art/PowerAscension')
textures={}
for source in measure['sources']:
    p=root/'ArtSource/Evolutions'/source['filename']
    assert hashlib.sha256(p.read_bytes()).hexdigest()==source['sha256']
    folder='/Game/Art/PowerAscension' if source['texture']=='DivineSpark' else dest
    task=unreal.AssetImportTask();task.filename=str(p);task.destination_path=folder;task.destination_name='T_'+source['texture']
    task.automated=task.save=task.replace_existing=True;tools.import_asset_tasks([task])
    tex=unreal.load_asset(folder+'/'+task.destination_name);assert tex
    for key,value in {'filter':unreal.TextureFilter.TF_NEAREST,'mip_gen_settings':unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        'compression_settings':unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,'srgb':True,'never_stream':True,
        'address_x':unreal.TextureAddress.TA_CLAMP,'address_y':unreal.TextureAddress.TA_CLAMP}.items():tex.set_editor_property(key,value)
    unreal.EditorAssetLibrary.save_loaded_asset(tex);textures[source['texture']]=tex

def material(name,folder=dest):
    m=unreal.load_asset(folder+'/'+name) or tools.create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(m)
    for k,v in {'shading_model':unreal.MaterialShadingModel.MSM_UNLIT,'blend_mode':unreal.BlendMode.BLEND_TRANSLUCENT,
        'two_sided':True,'disable_depth_test':False}.items():m.set_editor_property(k,v)
    return m
def node(m,cls):return lib.create_material_expression(m,cls)
def scalar(m,name,value):
    n=node(m,unreal.MaterialExpressionScalarParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value);return n
def vector(m,name,value):
    n=node(m,unreal.MaterialExpressionVectorParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',unreal.LinearColor(*value));return n
def custom(m,code,inputs,output=unreal.CustomMaterialOutputType.CMOT_FLOAT1):
    n=node(m,unreal.MaterialExpressionCustom);pins=[]
    for name in inputs:
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',output)
    for name,(expr,pin) in inputs.items():assert lib.connect_material_expressions(expr,pin,n,name)
    return n
def sample(m,texture,mapping):
    s=node(m,unreal.MaterialExpressionTextureSampleParameter2D);s.set_editor_property('parameter_name','AtlasTexture');s.set_editor_property('texture',texture)
    assert lib.connect_material_expressions(mapping,'',s,'UVs');return s
def save(m):
    lib.layout_material_expressions(m);lib.recompile_material(m);assert unreal.EditorAssetLibrary.save_loaded_asset(m)

m=material('M_EvolutionSprite');uv=node(m,unreal.MaterialExpressionTextureCoordinate)
mapped=custom(m,'float2 g=max(float2(GX,GY),1);float2 q=(min(floor(saturate(UV)*g),g-1)+.5)/g;return float2(U,V)+q*float2(W,H);',
    {'UV':(uv,''),'GX':(scalar(m,'GridX',48),''),'GY':(scalar(m,'GridY',48),''),
     'U':(scalar(m,'UOffset',0),''),'V':(scalar(m,'VOffset',0),''),'W':(scalar(m,'UScale',1),''),'H':(scalar(m,'VScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
s=sample(m,textures['TravelForms'],mapped);tint=vector(m,'Tint',(1,1,1,1))
base=custom(m,'return C*T;',{'C':(s,'RGB'),'T':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
# Copy the approved scenery lighting receiver verbatim; no independent lighting model.
reference=unreal.load_asset('/Game/Art/Environment/M_EnvironmentSprite');assert reference
receiver=lib.get_material_property_input_node(reference,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert receiver and receiver.get_editor_property('desc')=='StyxLightingOutput'
collection=unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting');assert collection
def light_parameter(name):
    n=node(m,unreal.MaterialExpressionCollectionParameter);n.set_editor_property('collection',collection);n.set_editor_property('parameter_name',name);return n
inputs={'Base':(base,''),'Position':(node(m,unreal.MaterialExpressionWorldPosition),''),'Enabled':(light_parameter('LightingEnabled'),''),'Receive':(scalar(m,'LightingReceive',1),'')}
for i in range(sum(str(v.get_editor_property('parameter_name')).startswith('LightPosition') for v in collection.get_editor_property('vector_parameters'))):inputs[f'P{i}']=(light_parameter(f'LightPosition{i}'),'');inputs[f'C{i}']=(light_parameter(f'LightColor{i}'),'')
color=custom(m,receiver.get_editor_property('code'),inputs,unreal.CustomMaterialOutputType.CMOT_FLOAT3);color.set_editor_property('desc','StyxLightingOutput')
cut0=vector(m,'FrameCut0',(0,0,0,0));cut1=vector(m,'FrameCut1',(0,0,0,0))
alpha=custom(m,'bool cut=(UV.x>=C0.x&&UV.x<C0.z&&UV.y>=C0.y&&UV.y<C0H)||(UV.x>=C1.x&&UV.x<C1.z&&UV.y>=C1.y&&UV.y<C1H);return step(.55,A)*T*(!cut&&all(UV>=Min.xy)&&all(UV<Max.xy)&&all(UV>=0)&&all(UV<=1)?1:0);',
    {'A':(s,'A'),'T':(tint,'A'),'UV':(mapped,''),'Min':(vector(m,'FrameBoundsMin',(0,0,0,0)),'RGB'),'Max':(vector(m,'FrameBoundsMax',(1,1,0,0)),'RGB'),
     'C0':(cut0,'RGB'),'C0H':(cut0,'A'),'C1':(cut1,'RGB'),'C1H':(cut1,'A')})
assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY);save(m)

# Marker and icon share precisely the same 32px alpha, source crop and aspect.
# Their yellow silhouette edge is part of one material pass, so it cannot drift
# from a separately high-resolution texture or reveal a fine-detail fallback.
spark=next(f for f in measure['forms'] if f['name']=='DivineSpark');frame=spark['frames'][2]
sw,sh=spark['source_size'];x,y,w,h=frame['canvas'];bounds=frame['bounds']
for name,outline in [('M_DivineSparkIcon32',False),('M_DivineSparkMarker32',True)]:
    m=material(name,'/Game/Art/PowerAscension');uv=node(m,unreal.MaterialExpressionTextureCoordinate)
    local=custom(m,'return (UV-.5)*1.15+.5;',{'UV':(uv,'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    samples={};center=None
    for yy in range(-1,2):
        for xx in range(-1,2):
            q=custom(m,f'float2 q=(floor(UV*32)+.5+float2({xx},{yy}))/32;return float2({x/sw:.12f},{y/sh:.12f})+q*float2({w/sw:.12f},{h/sh:.12f});',
                {'UV':(local,'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
            tex=sample(m,textures['DivineSpark'],q)
            a=custom(m,f'return step(.55,A)*(UV.x>={bounds[0]/sw:.12f}&&UV.x<{bounds[2]/sw:.12f}&&UV.y>={bounds[1]/sh:.12f}&&UV.y<{bounds[3]/sh:.12f}?1:0);',{'A':(tex,'A'),'UV':(q,'')})
            samples['A'+str(len(samples))]=(a,'')
            if xx==0 and yy==0:center=tex
    edge=custom(m,'return max(max(max(A0,A1),max(A2,A3)),max(max(A5,A6),max(A7,A8)))*(1-A4);',samples)
    opacity=scalar(m,'Opacity',1)
    outalpha=custom(m,'return saturate(A+E)*Opacity;' if outline else 'return A*Opacity;',{'A':samples['A4'],'E':(edge,''),'Opacity':(opacity,'')})
    rgb=custom(m,'float3 c=lerp(float3(1,.84,.06),C,A);return min(c*12.92,pow(max(c,0.00313067),1/2.4)*1.055-.055);',{'C':(center,'RGB'),'A':samples['A4']},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    lib.connect_material_property(rgb,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR);lib.connect_material_property(outalpha,'',unreal.MaterialProperty.MP_OPACITY);save(m)

report={'sources_unchanged':True,'textures':{name:t.get_path_name() for name,t in textures.items()},
    'world_material':dest+'/M_EvolutionSprite','ui_budget':32,'world_budget':48,'alpha_cutoff':.55,
    'authored_frames':sum(len(f['frames']) for f in measure['forms']),'forms':len(measure['forms']),
    'visual_acceptance':'Pending actual game captures; import success is not visual approval'}
(root/'Saved/EvolutionArtImport.json').write_text(json.dumps(report,indent=2)+'\n')
unreal.log('EVOLUTION ART IMPORT COMPLETE')
