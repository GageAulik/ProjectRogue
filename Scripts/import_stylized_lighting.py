"""Add bounded 2.5D lighting without repainting textures or replacing alpha graphs.

Idempotently wraps production color outputs. Original assets are copied once to
Saved/Backups/Before-Lighting-20260913 before any change.
"""
from pathlib import Path
import json, shutil
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
BACKUP=ROOT/'Saved/Backups/Before-Lighting-20260913/Materials'
DEST='/Game/Art/Lighting'
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
records=[]
PERSISTENT_LIGHTS=32
IMPACT_LIGHTS=4
LIGHT_COUNT=PERSISTENT_LIGHTS+IMPACT_LIGHTS

def backup(path):
    relative=Path(path.removeprefix('/Game/')).with_suffix('.uasset')
    source=ROOT/'Content'/relative
    target=BACKUP/relative
    if source.exists() and not target.exists():
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(source,target)

def save(asset):
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset)

path=DEST+'/MPC_RogueLighting'
collection=unreal.load_asset(path)
if not collection:
    collection=tools.create_asset('MPC_RogueLighting',DEST,unreal.MaterialParameterCollection,unreal.MaterialParameterCollectionFactoryNew())
    scalar=unreal.CollectionScalarParameter()
    scalar.set_editor_property('parameter_name','LightingEnabled')
    scalar.set_editor_property('default_value',1.0)
    collection.set_editor_property('scalar_parameters',[scalar])
    save(collection)
# Append to the existing collection, preserving the identities of parameters
# already referenced by receiver and shadow materials.
vectors=list(collection.get_editor_property('vector_parameters'))
names={str(v.get_editor_property('parameter_name')) for v in vectors}
for index in range(LIGHT_COUNT):
    for kind in ('Position','Color'):
        name=f'Light{kind}{index}'
        if name in names:
            continue
        vector=unreal.CollectionVectorParameter()
        vector.set_editor_property('parameter_name',name)
        vector.set_editor_property('default_value',unreal.LinearColor(0,0,0,1 if kind=='Position' else 0))
        vectors.append(vector)
collection.set_editor_property('vector_parameters',vectors)
save(collection)

def node(mat,cls): return lib.create_material_expression(mat,cls)
def connect(a,out,b,pin): assert lib.connect_material_expressions(a,out,b,pin)
def scalar(mat,name,value):
    n=node(mat,unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value)
    return n
def vector(mat,name,value):
    n=node(mat,unreal.MaterialExpressionVectorParameter)
    n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',unreal.LinearColor(*value))
    return n
def parameter(mat,name):
    n=node(mat,unreal.MaterialExpressionCollectionParameter)
    n.set_editor_property('collection',collection);n.set_editor_property('parameter_name',name)
    return n
def custom(mat,code,inputs,out=unreal.CustomMaterialOutputType.CMOT_FLOAT1):
    n=node(mat,unreal.MaterialExpressionCustom)
    pins=[]
    for name in inputs:
        p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',out)
    for name,(a,o) in inputs.items(): connect(a,o,n,name)
    return n
def finish(mat):
    lib.layout_material_expressions(mat);lib.recompile_material(mat);save(mat)
    records.append(mat.get_path_name())

receivers={
    '/Game/Art/Animations/M_RogueAnimated':'actor',
    '/Game/Art/M_RogueSprite':'actor',
    '/Game/Art/Environment/M_EnvironmentSprite':'scenery',
    '/Game/Art/Environment/M_EnvironmentGround':'ground',
    '/Game/Art/Environment/M_EnvironmentOverlay':'ground',
    '/Game/Art/Environment/M_StyxWater':'water',
}
for path,kind in receivers.items():
    mat=unreal.load_asset(path);assert mat,path
    backup(path)
    current=lib.get_material_property_input_node(mat,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    output=lib.get_material_property_input_node_output_name(mat,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert current,path+' has no color output'
    if current.get_editor_property('desc')=='StyxLightingOutput':
        # Retain the original input and old graph if tuning/reimporting this wrapper.
        inputs=lib.get_inputs_for_material_expression(mat,current)
        original=inputs[0]
        assert original
        base=original
        output=''
    else:
        base=current
    pos=node(mat,unreal.MaterialExpressionActorPositionWS if kind=='actor' else unreal.MaterialExpressionWorldPosition)
    inputs={'Base':(base,output),'Position':(pos,''),'Enabled':(parameter(mat,'LightingEnabled'),''),'Receive':(scalar(mat,'LightingReceive',1),'' )}
    for index in range(LIGHT_COUNT):
        inputs[f'P{index}']=(parameter(mat,f'LightPosition{index}'),'')
        inputs[f'C{index}']=(parameter(mat,f'LightColor{index}'),'')
    code='[branch] if(Enabled*Receive<.001) return Base; float2 at=(floor(Position.xy/3)+.5)*3; float3 illumination=0;\n'
    for i in range(LIGHT_COUNT):
        # Most visible sources affect only a small region. Reject the square
        # footprint before the length/falloff work, with no hardware point lights.
        code+=f'[branch] if(C{i}.a>.001){{float2 d=at-P{i}.xy; [branch] if(all(abs(d)<P{i}.ww)){{float t=saturate(1-length(d)/max(1,P{i}.w)); illumination+=C{i}.rgb*C{i}.a*t*t*(3-2*t);}}}}\n'
    # A capped additive lift reveals painted details in dark textures without
    # whitening spells/telegraphs, which are deliberately not receiver materials.
    ambient='float3(.91,.95,1.0)' if kind=='actor' else 'float3(.86,.91,.98)'
    additive='.032' if kind=='actor' else '.070' if kind=='water' else '.105'
    code+=f'illumination=min(illumination,float3(.9,.9,.9)); float3 lit=Base*({ambient}+illumination*.78)+illumination*{additive}; return lerp(Base,lit,saturate(Enabled*Receive));'
    result=custom(mat,code,inputs,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    result.set_editor_property('desc','StyxLightingOutput')
    assert lib.connect_material_property(result,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat)

# Later chapters and special props own copies of the receiver so that their
# sampling/alpha and ambient tuning can differ. Expand only their light loop,
# preserving those graphs, palettes, alpha, input connections and opt-out value.
copied_receivers=[
    '/Game/Art/Crossroads/M_WorldAtlas',
    '/Game/Art/Scarcity/M_ItemPixel32',
    '/Game/Art/Evolutions/M_EvolutionSprite',
    '/Game/Art/AshenDunes/M_DunesActor',
    '/Game/Art/AshenDunes/M_DunesProp',
    '/Game/Art/AshenDunes/M_DesertGround',
    '/Game/Art/AshenDunes/Animation/M_DunesAnimation',
    '/Game/Art/MourningCauseway/Animation/M_CausewayAnimation',
]
for path in copied_receivers:
    mat=unreal.load_asset(path)
    assert mat,path
    backup(path)
    receiver=lib.get_material_property_input_node(mat,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert isinstance(receiver,unreal.MaterialExpressionCustom),path
    old_code=receiver.get_editor_property('code')
    old_inputs=list(receiver.get_editor_property('inputs'))
    input_names={str(pin.get_editor_property('input_name')) for pin in old_inputs}
    assert {'Base','Position','Enabled','Receive','P0','C0'}<=input_names,path
    # Both existing receiver variants keep setup and final color tuning on
    # separate lines, with one light accumulation statement per intervening line.
    lines=old_code.splitlines()
    assert len(lines)>=3 and 'C0.a' in lines[1] and 'lerp(Base' in lines[-1],path
    light='illumination' if 'float3 illumination=0' in lines[0] else 'light'
    clauses=[]
    for i in range(LIGHT_COUNT):
        clauses.append(f'[branch] if(C{i}.a>.001){{float2 d=at-P{i}.xy; [branch] if(all(abs(d)<P{i}.ww)){{float t=saturate(1-length(d)/max(1,P{i}.w)); {light}+=C{i}.rgb*C{i}.a*t*t*(3-2*t);}}}}')
        for name in (f'P{i}',f'C{i}'):
            if name not in input_names:
                pin=unreal.CustomInput();pin.set_editor_property('input_name',name);old_inputs.append(pin)
    receiver.set_editor_property('inputs',old_inputs)
    receiver.set_editor_property('code','\n'.join([lines[0],*clauses,lines[-1]]))
    for i in range(LIGHT_COUNT):
        for name,collection_name in ((f'P{i}',f'LightPosition{i}'),(f'C{i}',f'LightColor{i}')):
            if name not in input_names:
                connect(parameter(mat,collection_name),'',receiver,name)
    finish(mat)

def shadow_material(name):
    path=DEST+'/'+name
    mat=unreal.load_asset(path) or tools.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('disable_depth_test',False)
    return mat

mat=shadow_material('M_ActorShadow')
mat.set_editor_property('used_with_instanced_static_meshes',True)
uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
tint=vector(mat,'Tint',(.002,.003,.005,.82))
instance=node(mat,unreal.MaterialExpressionPerInstanceCustomData)
instance.set_editor_property('data_index',0);instance.set_editor_property('const_default_value',1.0)
varying=node(mat,unreal.MaterialExpressionVertexInterpolator);connect(instance,'',varying,'VS')
opacity=custom(mat,'float2 p=(floor(UV*float2(24,16))+.5)/float2(24,16)*2-1; float d=dot(p,p); float a=d<.57?1:(d<.83?.72:(d<1?.25:0)); return a*Alpha*Instance*Enabled;',
    {'UV':(uv,''),'Alpha':(tint,'A'),'Instance':(varying,''),'Enabled':(parameter(mat,'LightingEnabled'),'')})
assert lib.connect_material_property(tint,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
finish(mat)

mat=shadow_material('M_PropShadow')
uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
mapped=custom(mat,'float v=1-UV.y; return float2((UV.x-.5)*Width+.5+(v-.5)*Shear,v);',
    {'UV':(uv,''),'Width':(scalar(mat,'ShadowWidthScale',1),''),'Shear':(scalar(mat,'ShadowShear',0),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
atlas=custom(mat,'return Offset.xy+UV*Scale.xy;',{'UV':(mapped,''),
    'Offset':(custom(mat,'return float2(U,V);',{'U':(scalar(mat,'UOffset',0),''),'V':(scalar(mat,'VOffset',0),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2),''),
    'Scale':(custom(mat,'return float2(U,V);',{'U':(scalar(mat,'UScale',1),''),'V':(scalar(mat,'VScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample=node(mat,unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name','AtlasTexture')
sample.set_editor_property('texture',unreal.load_asset('/Game/Art/Environment/T_Architecture'))
connect(atlas,'',sample,'UVs')
tint=vector(mat,'Tint',(.006,.010,.013,.26))
opacity=custom(mat,'float inside=step(0,UV.x)*step(UV.x,1)*step(0,UV.y)*step(UV.y,1); return inside*step(.2,Mask)*Alpha;',
    {'UV':(mapped,''),'Mask':(sample,'A'),'Alpha':(tint,'A')})
assert lib.connect_material_property(tint,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
finish(mat)

(ROOT/'Saved/LightingMaterialImport.json').write_text(json.dumps({'materials':records,'lights':LIGHT_COUNT,'persistent_lights':PERSISTENT_LIGHTS,'impact_lights':IMPACT_LIGHTS,'textures_repainted':0},indent=2))
unreal.log('STYX LIGHTING MATERIAL IMPORT COMPLETE '+str(len(records)))

# The refined Causeway bridge has four independent environment graphs, not
# descendants of the older generic terrain materials.
import runpy
runpy.run_path(str(ROOT/'Scripts/import_causeway_lighting.py'), run_name='__main__')
