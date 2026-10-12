"""Import the approved concept's native surfaces into independent lobby materials."""
from pathlib import Path
import json, hashlib
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
ART=ROOT/'ArtSource/LobbyRestart/ApprovedConcept'
DEST='/Game/Art/LobbyRestart/ApprovedConcept'
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
entries=json.loads((ART/'Native-Art-Manifest.json').read_text(encoding='utf-8'))['textures']
entries+=json.loads((ART/'Merchant-Surface-Manifest.json').read_text(encoding='utf-8'))['textures']
panels=json.loads((ART/'Generated-Panel-Manifest.json').read_text(encoding='utf-8'))['textures']
tasks=[]
for e in entries+panels:
    file=ART/e['production']
    assert hashlib.sha256(file.read_bytes()).hexdigest()==e['production_sha256']
    path=e.get('texture_asset',e.get('asset'))
    task=unreal.AssetImportTask()
    for key,value in dict(filename=str(file),destination_path=DEST,destination_name=path.rsplit('/',1)[-1],
                          automated=True,replace_existing=True,save=True).items():
        task.set_editor_property(key,value)
    tasks.append(task)
tools.import_asset_tasks(tasks)
textures={}
for e in entries+panels:
    path=e.get('texture_asset',e.get('asset'))
    texture=unreal.load_asset(path)
    assert texture, path
    wrapping=e.get('wrap',e['name'] in ('ApprovedPaving64','ApprovedStoneFaces64'))
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        srgb=e.get('srgb',True),never_stream=True,
        address_x=unreal.TextureAddress.TA_WRAP if wrapping else unreal.TextureAddress.TA_CLAMP,
        address_y=unreal.TextureAddress.TA_WRAP if wrapping else unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    textures[e['name']]=texture

def node(mat,cls):
    return lib.create_material_expression(mat,cls)
def wire(a,out,b,pin):
    assert lib.connect_material_expressions(a,out,b,pin), (str(a.get_class().get_name()),out,pin)
def vector(mat,name,value):
    n=node(mat,unreal.MaterialExpressionVectorParameter)
    n.set_editor_property('parameter_name',name)
    n.set_editor_property('default_value',unreal.LinearColor(*value))
    return n
def scalar(mat,name,value):
    n=node(mat,unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name',name)
    n.set_editor_property('default_value',value)
    return n
def custom(mat,code,inputs,kind):
    n=node(mat,unreal.MaterialExpressionCustom)
    pins=[]
    for name in inputs:
        p=unreal.CustomInput()
        p.set_editor_property('input_name',name)
        pins.append(p)
    n.set_editor_property('inputs',pins)
    n.set_editor_property('code',code)
    n.set_editor_property('output_type',kind)
    for name,(expr,out) in inputs.items(): wire(expr,out,n,name)
    return n

reports=[]
def surface(name,texture_name,vertex_colors=False,floor=False):
    path=DEST+'/'+name
    mat=unreal.load_asset(path) or tools.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    reveal=vertex_colors or name=='M_ApprovedPanel'
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_MASKED if reveal else unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property('two_sided',True)
    uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
    position=node(mat,unreal.MaterialExpressionWorldPosition)
    if floor:
        # Screen-pixel quantization samples the physical world plane without
        # changing the actual floor/mosaic/architecture projection.
        uv=custom(mat,'''float2 q=float2(dot(P.xy,float2(.70710678,.70710678)),dot(P.xy,float2(-.70710678,.70710678))*.766044443);
q=(floor(q/2.34375)+.5)*2.34375;
float2 w=float2(q.x-q.y/.766044443,q.x+q.y/.766044443)*.70710678;
return float2(w.x,-w.y)/150;''',{'P':(position,'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    sample=node(mat,unreal.MaterialExpressionTextureSampleParameter2D)
    sample.set_editor_property('parameter_name','AtlasTexture')
    sample.set_editor_property('texture',textures[texture_name])
    wire(uv,'',sample,'UVs')
    tint=vector(mat,'Tint',(1,1,1,1))
    gains={'M_ApprovedPaving':1.8,'M_ApprovedStructure':1.5,'M_ApprovedMosaic':.65,'M_ApprovedPanel':.85}
    inputs={'Base':(sample,'RGB'),'Tint':(tint,'RGB'),'ExposureScale':(scalar(mat,'EmissiveScale',gains[name]),'')}
    if vertex_colors:
        inputs['Face']=(node(mat,unreal.MaterialExpressionVertexColor),'')
    mosaic=name=='M_ApprovedMosaic'
    code='float3 result=Base*Tint*ExposureScale'+('*Face.rgb;' if vertex_colors else ';')
    if mosaic:
        world_uv=custom(mat,'''float2 q=float2(dot(P.xy,float2(.70710678,.70710678)),dot(P.xy,float2(-.70710678,.70710678))*.766044443);
q=(floor(q/2.34375)+.5)*2.34375;
float2 w=float2(q.x-q.y/.766044443,q.x+q.y/.766044443)*.70710678;
return float2(w.x,-w.y)/150;''',{'P':(position,'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        paving=node(mat,unreal.MaterialExpressionTextureSampleParameter2D)
        paving.set_editor_property('parameter_name','PavingTexture')
        paving.set_editor_property('texture',textures['ApprovedPaving64'])
        wire(world_uv,'',paving,'UVs')
        mask_sample=node(mat,unreal.MaterialExpressionTextureSampleParameter2D)
        mask_sample.set_editor_property('parameter_name','InlayMaskTexture')
        mask_sample.set_editor_property('texture',textures['ApprovedMosaicMask192'])
        wire(uv,'',mask_sample,'UVs')
        inputs['PavingBase']=(paving,'RGB')
        inputs['InlayMask']=(mask_sample,'R')
        inputs['PavingTint']=(vector(mat,'PavingTint',(1.20,1.15,.95,1)),'RGB')
        inputs['PavingExposureScale']=(scalar(mat,'PavingExposureScale',1.8),'')
        code='float3 result=lerp(PavingBase*PavingTint*PavingExposureScale,Base*Tint*ExposureScale,InlayMask);'
    if floor or mosaic:
        collection=unreal.load_asset('/Game/Art/Lighting/MPC_RogueLighting')
        assert collection
        enabled=node(mat,unreal.MaterialExpressionCollectionParameter)
        enabled.set_editor_property('collection',collection)
        enabled.set_editor_property('parameter_name','LightingEnabled')
        inputs['LightingEnabled']=(enabled,'')
        inputs['Position']=(position,'')
        code+='\nfloat3 illumination=0;\n'
        for index in range(36):
            for prefix,parameter in [('P','LightPosition'),('C','LightColor')]:
                expr=node(mat,unreal.MaterialExpressionCollectionParameter)
                expr.set_editor_property('collection',collection)
                expr.set_editor_property('parameter_name',parameter+str(index))
                inputs[prefix+str(index)]=(expr,'')
            code+='[branch] if(C%d.a>.001){float2 delta=Position.xy-P%d.xy;[branch] if(all(abs(delta)<P%d.ww)){float f=saturate(1-length(delta)/max(1,P%d.w));illumination+=C%d.rgb*C%d.a*f*f;}}\n'%(index,index,index,index,index,index)
        code+='result+=min(illumination,float3(.65,.65,.65))*.035*saturate(LightingEnabled);'
    code+='\nreturn result;'
    color=custom(mat,code,inputs,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if reveal:
        mask=custom(mat,'float2 p=floor(Parameters.SvPosition.xy/3);float threshold=frac(dot(p,float2(.25,.5)))+.125;return step(threshold,Fade);',
            {'Fade':(scalar(mat,'ForegroundVisibility',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        assert lib.connect_material_property(mask,'',unreal.MaterialProperty.MP_OPACITY_MASK)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
    reports.append(dict(material=path,texture=texture_name,blend='masked' if reveal else 'opaque',native_source=True,
        emissive_scale=gains[name],floor_lighting_local=floor or mosaic,foreground_fade_parameter=reveal,
        inlay_mask_blends_identical_world_paving=mosaic))

surface('M_ApprovedPaving','ApprovedPaving64',floor=True)
surface('M_ApprovedStructure','ApprovedStoneFaces64',vertex_colors=True)
surface('M_ApprovedMosaic','ApprovedMosaic192')
surface('M_ApprovedPanel','Achievement')
report=ROOT/'Saved/Validation/ApprovedConcept-20261009/Import/Import-Report.json'
report.parent.mkdir(parents=True,exist_ok=True)
report.write_text(json.dumps(dict(textures=[e.get('texture_asset',e.get('asset')) for e in entries+panels],materials=reports),indent=2)+'\n',encoding='utf-8')
unreal.log('APPROVED_CONCEPT_NATIVE_MATERIALS_IMPORTED')
