"""Import unchanged authored sheets. Rendering enforces each native pixel budget."""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
source = root / 'ArtSource/AshenDunes/Animation'
destination = '/Game/Art/AshenDunes/Animation'
names = ['DuneHoplite', 'SandScorpion', 'EmberLamia', 'BronzeSentinel',
         'SandboundShade', 'SpearCommander', 'ScorpionKing', 'OracleLamia',
         'BronzeGuardian', 'Talos']
assert all((source / (name + '.png')).is_file() for name in names)
contact = root / 'ArtSource/AshenDunes/ContactMelee'
contact_sheets = json.loads((contact / 'Measurements.json').read_text())['sheets']
assert len(contact_sheets) == 3
entries = [(name, source / (name + '.png'), destination, 'T_' + name) for name in names]
entries += [(s['name'].removesuffix('Melee') + 'Melee', contact / s['file'], '/Game/Art/AshenDunes/ContactMelee', 'T_' + s['name'].removesuffix('Melee') + 'Melee') for s in contact_sheets]
assert unreal.load_asset('/Game/Art/AshenDunes/M_DunesActor')
unreal.EditorAssetLibrary.make_directory(destination)
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {}
for name, path, folder, asset in entries:
    unreal.EditorAssetLibrary.make_directory(folder)
    task = unreal.AssetImportTask()
    task.filename = str(path)
    task.destination_path = folder
    task.destination_name = asset
    task.automated = task.save = task.replace_existing = True
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(folder + '/' + asset)
    assert texture
    for key, value in {
        'filter': unreal.TextureFilter.TF_NEAREST,
        'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        'srgb': True, 'never_stream': True,
        'address_x': unreal.TextureAddress.TA_CLAMP,
        'address_y': unreal.TextureAddress.TA_CLAMP
    }.items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    report[name] = {'source': str(path.relative_to(root)),
                    'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                    'effective_budget': 80 if name == 'Talos' else 48 if name.endswith('Melee') or names.index(name) < 5 else 64}
(root / 'Saved/DunesAnimationImport.json').write_text(json.dumps(report, indent=2))
unreal.log('DUNES ANIMATION IMPORT COMPLETE')

# Same lighting receiver and pixel sampler as Dunes actors, with own-frame masking.
dest=destination
lib=unreal.MaterialEditingLibrary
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

m=material('M_DunesAnimation')
uv=node(m,unreal.MaterialExpressionTextureCoordinate)
mapped=custom(m,'float2 grid=max(float2(GX,GY),1);float2 q=(min(floor(saturate(UV)*grid),grid-1)+.5)/grid;return float2(U,V)+q*float2(W,H);',
    {'UV':(uv,''),'GX':(scalar(m,'GridX',48),''),'GY':(scalar(m,'GridY',48),''),
     'U':(scalar(m,'UOffset',0),''),'V':(scalar(m,'VOffset',0),''),
     'W':(scalar(m,'UScale',1),''),'H':(scalar(m,'VScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
tex=sample(m,unreal.load_asset(destination+'/T_DuneHoplite'),'AtlasTexture',mapped)
tint=vector(m,'Tint',(1,1,1,1))
color=custom(m,'return Color*Tint;',{'Color':(tex,'RGB'),'Tint':(tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
lit=lighting(m,color,True)
alpha=custom(m,'return step(.55,A)*Tint*step(Minimum.x,UV.x)*step(Minimum.y,UV.y)*step(UV.x,Maximum.x)*step(UV.y,Maximum.y);',
    {'A':(tex,'A'),'Tint':(tint,'A'),'UV':(mapped,''),
     'Minimum':(vector(m,'FrameBoundsMin',(0,0,0,0)),''),
     'Maximum':(vector(m,'FrameBoundsMax',(1,1,0,0)),'')})
assert lib.connect_material_property(lit,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
save(m)
unreal.log('DUNES ANIMATION MATERIAL COMPLETE')
