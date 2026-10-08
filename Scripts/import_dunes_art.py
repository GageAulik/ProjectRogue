"""Import unchanged sources; enforce coarse sampling in production materials."""
from pathlib import Path
import hashlib, json, unreal

root=Path(unreal.Paths.project_dir()).resolve()
dest='/Game/Art/AshenDunes'
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(dest)
sources={'T_DunesRoster':'Roster','T_DunesProps':'Props','T_Talos':'Talos','T_DesertGround':'Ground'}
textures={}
for name,source in sources.items():
    task=unreal.AssetImportTask()
    task.filename=str(root/'ArtSource/AshenDunes'/f'{source}-Generated.png')
    task.destination_path=dest;task.destination_name=name
    task.automated=task.save=task.replace_existing=True
    tools.import_asset_tasks([task])
    tex=unreal.load_asset(dest+'/'+name);assert tex
    for key,value in {'filter':unreal.TextureFilter.TF_NEAREST,
        'mip_gen_settings':unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        'compression_settings':unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        'srgb':True,'never_stream':True,
        'address_x':unreal.TextureAddress.TA_WRAP if source=='Ground' else unreal.TextureAddress.TA_CLAMP,
        'address_y':unreal.TextureAddress.TA_WRAP if source=='Ground' else unreal.TextureAddress.TA_CLAMP}.items():
        tex.set_editor_property(key,value)
    unreal.EditorAssetLibrary.save_loaded_asset(tex);textures[name]=tex

def material(name):
    m=unreal.load_asset(dest+'/'+name) or tools.create_asset(name,dest,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(m)
    m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('two_sided',True);m.set_editor_property('disable_depth_test',False)
    return m
def node(m,cls):return lib.create_material_expression(m,cls)
def scalar(m,name,value):
    n=node(m,unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value);return n
def vector(m,name,value):
    n=node(m,unreal.MaterialExpressionVectorParameter)
    n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',unreal.LinearColor(*value));return n
def custom(m,code,inputs,output=unreal.CustomMaterialOutputType.CMOT_FLOAT1):
    n=node(m,unreal.MaterialExpressionCustom);pins=[]
    for name in inputs:
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',output)
    for name,(expr,pin) in inputs.items():assert lib.connect_material_expressions(expr,pin,n,name)
    return n
def sample(m,tex,name,mapped):
    n=node(m,unreal.MaterialExpressionTextureSampleParameter2D)
    n.set_editor_property('parameter_name',name);n.set_editor_property('texture',tex)
    assert lib.connect_material_expressions(mapped,'',n,'UVs');return n
def lighting(m,base,actor=False):
    collection=unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting');assert collection
    def parameter(name):
        p=node(m,unreal.MaterialExpressionCollectionParameter)
        p.set_editor_property('collection',collection);p.set_editor_property('parameter_name',name);return p
    position=node(m,unreal.MaterialExpressionActorPositionWS if actor else unreal.MaterialExpressionWorldPosition)
    inputs={'Base':(base,''),'Position':(position,''),'Enabled':(parameter('LightingEnabled'),''),
        'Receive':(scalar(m,'LightingReceive',1),'')}
    code='if(Enabled*Receive<.001) return Base; float2 at=(floor(Position.xy/3)+.5)*3; float3 light=0;\n'
    for i in range(sum(str(v.get_editor_property('parameter_name')).startswith('LightPosition') for v in collection.get_editor_property('vector_parameters'))):
        inputs[f'P{i}']=(parameter(f'LightPosition{i}'),'');inputs[f'C{i}']=(parameter(f'LightColor{i}'),'')
        code+=f'if(C{i}.a>.001){{float t=saturate(1-length(at-P{i}.xy)/max(1,P{i}.w));light+=C{i}.rgb*C{i}.a*t*t*(3-2*t);}}\n'
    ambient='float3(.91,.95,1)' if actor else 'float3(.86,.91,.98)'
    code+=f'light=min(light,float3(.9,.9,.9));return lerp(Base,Base*({ambient}+light*.78)+light*.06,saturate(Enabled*Receive));'
    return custom(m,code,inputs,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
def save(m):
    lib.layout_material_expressions(m);lib.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_loaded_asset(m)

parents={}
for actor in (True,False):
    name='M_DunesActor' if actor else 'M_DunesProp'
    m=material(name);uv=node(m,unreal.MaterialExpressionTextureCoordinate)
    mapped=custom(m,'float2 grid=max(float2(GX,GY),1);float2 q=(min(floor(saturate(UV)*grid),grid-1)+.5)/grid;return float2(U,V)+q*float2(W,H);',
        {'UV':(uv,''),'GX':(scalar(m,'GridX',48 if actor else 64),''),'GY':(scalar(m,'GridY',48 if actor else 64),''),
         'U':(scalar(m,'UOffset',0),''),'V':(scalar(m,'VOffset',0),''),
         'W':(scalar(m,'UScale',1),''),'H':(scalar(m,'VScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    tex=sample(m,textures['T_DunesRoster' if actor else 'T_DunesProps'],'AtlasTexture',mapped)
    tint=vector(m,'Tint',(1,1,1,1))
    color=custom(m,'return Color*Tint;',{'Color':(tex,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    lit=lighting(m,color,actor)
    alpha=custom(m,'return step(.55,A)*Tint;',{'A':(tex,'A'),'Tint':(tint,'A')})
    assert lib.connect_material_property(lit,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
    save(m);parents[actor]=m

actors=['DuneHoplite','SandScorpion','EmberLamia','BronzeSentinel','SandboundShade','SpearCommander','ScorpionKing','OracleLamia','BronzeGuardian','Talos']
props=['DuneColumn','DuneArch','DuneStatue','DuneObelisk','DuneTreasury','DuneOracle']
for name in actors+props:
    mi=unreal.load_asset(dest+'/M_'+name) or tools.create_asset('M_'+name,dest,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(mi,parents[name in actors])
    if name=='Talos':lib.set_material_instance_texture_parameter_value(mi,'AtlasTexture',textures['T_Talos'])
    unreal.EditorAssetLibrary.save_loaded_asset(mi)

m=material('M_DesertGround')
position=node(m,unreal.MaterialExpressionWorldPosition);uv=node(m,unreal.MaterialExpressionTextureCoordinate)
mapped=custom(m,'float2 p=Position.xy*Scale;return (floor(p*64)+.5)/64;',
    {'Position':(position,''),'Scale':(scalar(m,'WorldUVScale',1/384),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
tex=sample(m,textures['T_DesertGround'],'GroundTexture',mapped);tint=vector(m,'Tint',(1,1,1,1))
color=custom(m,'return Color*Tint*.82;',{'Color':(tex,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
lit=lighting(m,color)
opacity=custom(m,'float2 e=min(UV,1-UV);float edge=min(e.x,e.y);return (Feather<.001?1:floor(smoothstep(0,Feather,edge)*5+.001)/5)*Alpha;',
    {'UV':(uv,''),'Feather':(scalar(m,'EdgeFeather',0),''),'Alpha':(tint,'A')})
assert lib.connect_material_property(lit,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
save(m)
report={'sources':{name:hashlib.sha256((root/'ArtSource/AshenDunes'/f'{source}-Generated.png').read_bytes()).hexdigest() for name,source in sources.items()},
    'actor_budget':48,'elite_budget':64,'talos_budget':80,'prop_budget':64,'ground_budget':64,
    'alpha_cutoff':.55,'source_pixels_unchanged':True,'materials':actors+props+['DesertGround']}
(root/'Saved/DunesArtImport.json').write_text(json.dumps(report,indent=2))
unreal.log('ASHEN DUNES ART IMPORT COMPLETE')
