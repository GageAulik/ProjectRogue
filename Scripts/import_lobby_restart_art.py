"""Import original restart assets and independent lobby-only materials in Unreal."""
from pathlib import Path
import hashlib
import json
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT/'ArtSource/LobbyRestart'
DEST = '/Game/Art/LobbyRestart'
manifest = json.loads((ART/'LobbyRestart-Manifest.json').read_text())
layout = json.loads((ART/'Layout-Manifest.json').read_text())
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
textures = {}
tasks = []
for entry in manifest['textures']:
    path = ART/entry['production']
    assert hashlib.sha256(path.read_bytes()).hexdigest() == entry['production_sha256']
    task = unreal.AssetImportTask()
    for key, value in dict(filename=str(path), destination_path=DEST,
                           destination_name='T_Restart_'+entry['name'], automated=True,
                           replace_existing=True, save=True).items():
        task.set_editor_property(key, value)
    tasks.append(task)
tools.import_asset_tasks(tasks)
for entry in manifest['textures']:
    texture = unreal.load_asset(entry['asset'])
    assert texture
    for key, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
                           mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                           compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
                           srgb=True, never_stream=True,
                           address_x=unreal.TextureAddress.TA_WRAP if entry['name']=='Paving' else unreal.TextureAddress.TA_CLAMP,
                           address_y=unreal.TextureAddress.TA_WRAP if entry['name']=='Paving' else unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(key, value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    textures[entry['name']] = texture


def node(mat, cls): return lib.create_material_expression(mat, cls)


def connect(a, out, b, pin):
    assert lib.connect_material_expressions(a, out, b, pin)


def scalar(mat, name, value):
    result = node(mat, unreal.MaterialExpressionScalarParameter)
    result.set_editor_property('parameter_name', name)
    result.set_editor_property('default_value', value)
    return result


def vector(mat, name, value):
    result = node(mat, unreal.MaterialExpressionVectorParameter)
    result.set_editor_property('parameter_name', name)
    result.set_editor_property('default_value', unreal.LinearColor(*value))
    return result


def custom(mat, code, inputs, kind):
    expression = node(mat, unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    expression.set_editor_property('inputs', pins)
    expression.set_editor_property('code', code)
    expression.set_editor_property('output_type', kind)
    for name, (source, output) in inputs.items(): connect(source, output, expression, name)
    return expression


def save(mat):
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)


# Clone only the lighting receivers, retaining the established bounded source
# identities. Old textures/art stay in their historical directory unchanged.
for name, source in [('M_RestartSprite', '/Game/Art/Lobby/M_LobbySprite')]:
    path = DEST+'/'+name
    mat = unreal.load_asset(path) or unreal.EditorAssetLibrary.duplicate_asset(source, path)
    assert mat
    # Traverse inputs without depending on editor graph naming or array APIs.
    visited = set()
    alpha_sources = {}
    def visit(expression):
        if not expression or expression.get_path_name() in visited: return
        visited.add(expression.get_path_name())
        if isinstance(expression, unreal.MaterialExpressionTextureSampleParameter2D):
            expression.set_editor_property('texture', textures['Pillar'])
            alpha_sources['sample'] = expression
        if isinstance(expression, unreal.MaterialExpressionVectorParameter) and str(expression.get_editor_property('parameter_name'))=='Tint':
            alpha_sources['tint'] = expression
        if isinstance(expression, unreal.MaterialExpressionCustom):
            code = expression.get_editor_property('code')
            expression.set_editor_property('code', code.replace('Position.xy/4', 'Position.xy/2.34375').replace(')*4;', ')*2.34375;'))
        for previous in lib.get_inputs_for_material_expression(mat, expression): visit(previous)
    for prop in [unreal.MaterialProperty.MP_EMISSIVE_COLOR, unreal.MaterialProperty.MP_OPACITY]:
        visit(lib.get_material_property_input_node(mat, prop))
    opacity = lib.get_material_property_input_node(mat, unreal.MaterialProperty.MP_OPACITY)
    # Crisp native alpha removes generated soft exterior halos at draw time.
    clipped = custom(mat, 'return step(.5,Alpha)*Opacity;',
                     {'Alpha':(alpha_sources['sample'],'A'),'Opacity':(alpha_sources['tint'],'A')},
                     unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    assert lib.connect_material_property(clipped, '', unreal.MaterialProperty.MP_OPACITY)
    save(mat)


def make_surface(name, texture_name, floor=False):
    path = DEST+'/'+name
    mat = unreal.load_asset(path) or tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided', True)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED if floor else unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('disable_depth_test', False)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
    if floor:
        uv = custom(mat, '''float2 p=float2(dot(Position.xy,float2(.70710678,.70710678)),dot(Position.xy,float2(-.70710678,.70710678))*.766044443);
p=(floor(p/2.34375)+.5)*2.34375;
return float2(p.x-p.y/.766044443,p.x+p.y/.766044443)*.70710678/300;''',
                    {'Position': (node(mat, unreal.MaterialExpressionWorldPosition), '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    elif texture_name == 'Dial':
        # Keep painted pixels square in the projected screen plane even though
        # the dial itself lies on the physical, foreshortened world floor.
        uv = custom(mat, '''float2 d=Position.xy-Origin.xy;
float2 p=float2(dot(d,float2(.70710678,.70710678)),dot(d,float2(-.70710678,.70710678))*.766044443);
p=(floor(p/2.34375)+.5)*2.34375;
return p/float2(1102,1102*.766044443)+.5;''',
                    {'Position': (node(mat, unreal.MaterialExpressionWorldPosition), ''),
                     'Origin': (vector(mat,'Origin',(0,0,0,0)),'RGB')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    sample = node(mat, unreal.MaterialExpressionTextureSampleParameter2D)
    sample.set_editor_property('parameter_name', 'AtlasTexture')
    sample.set_editor_property('texture', textures[texture_name])
    connect(uv, '', sample, 'UVs')
    tint = vector(mat, 'Tint', (1,1,1,1))
    inputs = {'Base': (sample,'RGB'), 'Tint': (tint,'RGB'),
              'Position': (node(mat,unreal.MaterialExpressionWorldPosition), ''),
              'Origin': (vector(mat,'Origin',(0,0,0,0)),'RGB')}
    # Stronger cool light around the dial, dim peripheral floors, no global wash.
    lighting_code = '''float d=length(Position.xy-Origin.xy);
float focus=saturate(1-d/1250);
float3 result=Base*Tint*lerp(.32,.88,focus*focus);
float3 illumination=0;
'''
    if floor:
        collection=unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting')
        assert collection
        enabled=node(mat,unreal.MaterialExpressionCollectionParameter)
        enabled.set_editor_property('collection',collection)
        enabled.set_editor_property('parameter_name','LightingEnabled')
        inputs['LightingEnabled']=(enabled,'')
        for index in range(36):
            for prefix,parameter in [('P','LightPosition'),('C','LightColor')]:
                expression=node(mat,unreal.MaterialExpressionCollectionParameter)
                expression.set_editor_property('collection',collection)
                expression.set_editor_property('parameter_name',parameter+str(index))
                inputs[prefix+str(index)]=(expression,'')
            lighting_code+='[branch] if(C%d.a>.001){float2 delta=Position.xy-P%d.xy;[branch] if(all(abs(delta)<P%d.ww)){float falloff=saturate(1-length(delta)/max(1,P%d.w));illumination+=C%d.rgb*C%d.a*falloff*falloff;}}\n' % (index,index,index,index,index,index)
        lighting_code+='return result+min(illumination,float3(.8,.8,.8))*.06*saturate(LightingEnabled);'
    color = custom(mat, lighting_code if floor else 'return Base*Tint;', inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if floor:
        points=layout['floor_outline_plan']
        literals=','.join('float2(%.8f,%.8f)' % tuple(p) for p in points)
        code='''float2 p=float2(dot(Position.xy,float2(.70710678,.70710678)),dot(Position.xy,float2(-.70710678,.70710678)));
static const float2 outline[%d]={%s};
bool inside=false;
[loop] for(int i=0,j=%d;i<%d;j=i++) {
float2 a=outline[i],b=outline[j];
if((a.y>p.y)!=(b.y>p.y)) { if(p.x<(b.x-a.x)*(p.y-a.y)/(b.y-a.y)+a.x) inside=!inside; }
}
return inside?1:0;''' % (len(points),literals,len(points)-1,len(points))
        mask=custom(mat,code,{'Position':(node(mat,unreal.MaterialExpressionWorldPosition),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        assert lib.connect_material_property(mask,'',unreal.MaterialProperty.MP_OPACITY_MASK)
    else:
        assert lib.connect_material_property(sample, 'A', unreal.MaterialProperty.MP_OPACITY)
    save(mat)


make_surface('M_RestartPaving','Paving',True)
if 'Dial' in textures: make_surface('M_RestartDial','Dial')

# The retained fire needs only its original atlas, frame crop and opacity.
# Author this graph directly so repeated imports cannot inherit stale emission
# UV/lighting expressions from a historical lobby material.
path=DEST+'/M_RestartEmission'
fire_mat=unreal.load_asset(path) or tools.create_asset('M_RestartEmission',DEST,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(fire_mat)
fire_mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
fire_mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
fire_mat.set_editor_property('two_sided',True)
fire_mat.set_editor_property('disable_depth_test',False)
fire_uv=custom(fire_mat,'return UV*float2(UScale,VScale)+float2(UOffset,VOffset);',
    {'UV':(node(fire_mat,unreal.MaterialExpressionTextureCoordinate),''),
     'UScale':(scalar(fire_mat,'UScale',.25),''),'VScale':(scalar(fire_mat,'VScale',.5),''),
     'UOffset':(scalar(fire_mat,'UOffset',0),''),'VOffset':(scalar(fire_mat,'VOffset',0),'')},
    unreal.CustomMaterialOutputType.CMOT_FLOAT2)
fire_sample=node(fire_mat,unreal.MaterialExpressionTextureSampleParameter2D)
fire_sample.set_editor_property('parameter_name','AtlasTexture')
fire_sample.set_editor_property('texture',textures['Campfire'])
connect(fire_uv,'',fire_sample,'UVs')
fire_tint=vector(fire_mat,'Tint',(1,1,1,1))
fire_color=custom(fire_mat,'return Base*Tint;',{'Base':(fire_sample,'RGB'),'Tint':(fire_tint,'RGB')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
fire_alpha=custom(fire_mat,'return step(.5,Alpha)*Opacity;',{'Alpha':(fire_sample,'A'),'Opacity':(fire_tint,'A')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_property(fire_color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(fire_alpha,'',unreal.MaterialProperty.MP_OPACITY)
save(fire_mat)

path=DEST+'/M_RestartBeacon'
mat=unreal.load_asset(path) or tools.create_asset('M_RestartBeacon',DEST,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('two_sided',True)
uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
rgba=custom(mat,'''float2 p=(floor(UV*float2(24,72))+.5)/float2(24,72);
float x=abs(p.x-.5),y=1-p.y;
float diamond=step(x+abs(y-.10)*.55,.18)*step(y,.25);
float t=floor(Clock*8)/8;
float rays=step(x,.045+.022*sin(y*23+t))*step(.12,y)*saturate(1-y);
float shards=step(x,.13*(1-y))*step(.18,y)*step(.57,frac(y*7+t*.25));
float alpha=max(diamond,max(rays*.28,shards*.34)*Beam);
return float4(Tint*(diamond*.8+rays*.5+shards*.25),alpha);''',
 {'UV':(uv,''),'Tint':(vector(mat,'Tint',(.1,.84,.32,1)),'RGB'),
  'Clock':(scalar(mat,'Clock',0),''),'Beam':(scalar(mat,'Beam',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT4)
color=node(mat,unreal.MaterialExpressionComponentMask)
for key,value in dict(r=True,g=True,b=True,a=False).items():color.set_editor_property(key,value)
connect(rgba,'',color,'')
assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
alpha=node(mat,unreal.MaterialExpressionComponentMask)
for key,value in dict(r=False,g=False,b=False,a=True).items():alpha.set_editor_property(key,value)
connect(rgba,'',alpha,'')
assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
save(mat)
# Ambient spark material is an independent clone of the authored native effect.
particles=unreal.load_asset(DEST+'/M_RestartParticles') or unreal.EditorAssetLibrary.duplicate_asset('/Game/Art/Lobby/M_LobbyParticles',DEST+'/M_RestartParticles')
assert particles and unreal.EditorAssetLibrary.save_loaded_asset(particles)
(ROOT/'Saved/LobbyRestartArtImport.json').write_text(json.dumps(dict(
    status='Imported; runtime screenshots required',textures=len(textures),
    reference_pixels_imported=False,manifest=str(ART/'LobbyRestart-Manifest.json')),indent=2)+'\n')
unreal.log('LOBBY_RESTART_ART_IMPORTED')
