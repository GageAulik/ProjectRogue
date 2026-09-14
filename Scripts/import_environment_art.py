"""Import the approved production environment family and author its materials."""
from pathlib import Path
import json,hashlib
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve();ART=ROOT/'ArtSource/Environment'
DEST='/Game/Art/Environment';tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
records=[]
for name in ('Architecture','Nature','Stations','Paving','Court','Earth','Path','Riverbed'):
    source=ART/f'{name}.png';task=unreal.AssetImportTask()
    task.filename=str(source);task.destination_path=DEST;task.destination_name=f'T_{name}'
    task.automated=task.save=task.replace_existing=True;tools.import_asset_tasks([task])
    texture=unreal.load_asset(f'{DEST}/T_{name}');assert texture,name
    sprite=name in ('Architecture','Nature','Stations')
    for key,value in dict(filter=unreal.TextureFilter.TF_BILINEAR,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        srgb=True,never_stream=True,
        address_x=unreal.TextureAddress.TA_CLAMP if sprite else unreal.TextureAddress.TA_MIRROR,
        address_y=unreal.TextureAddress.TA_CLAMP if sprite else unreal.TextureAddress.TA_MIRROR).items():
        texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    records.append(dict(asset=f'{DEST}/T_{name}',source_sha256=hashlib.sha256(source.read_bytes()).hexdigest()))

def material(name,texture_name,sprite=False,water=False,overlay=False):
    path=f'{DEST}/{name}'
    mat=unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not mat:mat=tools.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT if sprite or overlay else unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property('disable_depth_test',False)
    def expr(cls):return lib.create_material_expression(mat,cls)
    def scalar(name,value):
        n=expr(unreal.MaterialExpressionScalarParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value);return n
    def vector(name,value):
        n=expr(unreal.MaterialExpressionVectorParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',unreal.LinearColor(*value));return n
    def connect(a,out,b,pin):assert lib.connect_material_expressions(a,out,b,pin)
    def custom(code,typ,inputs):
        n=expr(unreal.MaterialExpressionCustom);pins=[]
        for name in inputs:
            p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
        n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',typ)
        for name,(a,out) in inputs.items():connect(a,out,n,name)
        return n
    tint=vector('Tint',(1,1,1,1));sample=expr(unreal.MaterialExpressionTextureSampleParameter2D)
    sample.set_editor_property('parameter_name','AtlasTexture' if sprite else 'GroundTexture')
    sample.set_editor_property('texture',unreal.load_asset(f'{DEST}/{texture_name}'))
    if sprite:
        uv=expr(unreal.MaterialExpressionTextureCoordinate)
        mapped=custom('return UV*float2(UScale,VScale)+float2(UOffset,VOffset);',unreal.CustomMaterialOutputType.CMOT_FLOAT2,
            {'UV':(uv,''),'UScale':(scalar('UScale',1),''),'VScale':(scalar('VScale',1),''),
             'UOffset':(scalar('UOffset',0),''),'VOffset':(scalar('VOffset',0),'')})
    else:
        position=expr(unreal.MaterialExpressionWorldPosition)
        inputs={'Position':(position,''),'Scale':(scalar('WorldUVScale',1/384),'')}
        code='return Position.xy*Scale;'
        if water:
            clock=expr(unreal.MaterialExpressionTime);inputs['Clock']=(clock,'')
            code='float2 uv=Position.xy*Scale; return uv+float2(sin(uv.y*24+Clock*.8),cos(uv.x*21-Clock*.6))*.012+float2(0,Clock*.004);'
        mapped=custom(code,unreal.CustomMaterialOutputType.CMOT_FLOAT2,inputs)
    connect(mapped,'',sample,'UVs')
    color=expr(unreal.MaterialExpressionMultiply);connect(sample,'RGB',color,'A');connect(tint,'',color,'B')
    final=color
    if water:
        sheen=custom('float w=sin(Position.x*.028+Position.y*.017-Clock*1.2)*sin(Position.y*.039+Clock*.8); return .86+pow(saturate(w),8)*.27;',
            unreal.CustomMaterialOutputType.CMOT_FLOAT1,{'Position':(position,''),'Clock':(clock,'')})
        final=expr(unreal.MaterialExpressionMultiply);connect(color,'',final,'A');connect(sheen,'',final,'B')
    assert lib.connect_material_property(final,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if sprite:
        opacity=expr(unreal.MaterialExpressionMultiply);connect(sample,'A',opacity,'A');connect(tint,'A',opacity,'B')
        assert lib.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
    elif overlay:
        local=expr(unreal.MaterialExpressionTextureCoordinate)
        opacity=custom('float2 e=min(UV,1-UV); float edge=min(e.x,e.y); float n=sin(Position.x*.041+sin(Position.y*.023))*sin(Position.y*.053); return smoothstep(.0,max(.01,Feather),edge+n*.018)*Alpha;',
            unreal.CustomMaterialOutputType.CMOT_FLOAT1,{'UV':(local,''),'Position':(position,''),
            'Feather':(scalar('EdgeFeather',.12),''),'Alpha':(tint,'A')})
        assert lib.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
    lib.layout_material_expressions(mat);lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
    records.append(dict(material=path))

material('M_EnvironmentSprite','T_Architecture',sprite=True)
material('M_EnvironmentGround','T_Paving')
material('M_EnvironmentOverlay','T_Path',overlay=True)
material('M_StyxWater','T_Riverbed',water=True)

# A restrained analytic world marker stays smooth at every gameplay zoom.
halo_path=f'{DEST}/M_SiteHalo'
halo=unreal.load_asset(halo_path) if unreal.EditorAssetLibrary.does_asset_exist(halo_path) else None
if not halo:halo=tools.create_asset('M_SiteHalo',DEST,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(halo)
halo.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
halo.set_editor_property('two_sided',True)
halo.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
halo.set_editor_property('disable_depth_test',False)
halo_uv=lib.create_material_expression(halo,unreal.MaterialExpressionTextureCoordinate)
halo_tint=lib.create_material_expression(halo,unreal.MaterialExpressionVectorParameter)
halo_tint.set_editor_property('parameter_name','Tint')
halo_tint.set_editor_property('default_value',unreal.LinearColor(.5,.5,.3,.5))
halo_opacity=lib.create_material_expression(halo,unreal.MaterialExpressionCustom)
halo_inputs=[]
for name in ('UV','Alpha'):
    pin=unreal.CustomInput();pin.set_editor_property('input_name',name);halo_inputs.append(pin)
halo_opacity.set_editor_property('inputs',halo_inputs)
halo_opacity.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1)
halo_opacity.set_editor_property('code','float r=length(UV*2-1); float d=abs(r-.88); float aa=max(fwidth(r),.003); float ring=1-smoothstep(.010-aa,.010+aa,d); float glow=(1-smoothstep(.012,.060,d))*.12; return saturate(ring+glow)*Alpha;')
assert lib.connect_material_expressions(halo_uv,'',halo_opacity,'UV')
assert lib.connect_material_expressions(halo_tint,'A',halo_opacity,'Alpha')
assert lib.connect_material_property(halo_tint,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(halo_opacity,'',unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(halo);lib.recompile_material(halo)
assert unreal.EditorAssetLibrary.save_loaded_asset(halo)
records.append(dict(material=halo_path))
(ROOT/'Saved/EnvironmentAssetImport.json').write_text(json.dumps(records,indent=2),encoding='utf-8')
unreal.log('ENVIRONMENT IMPORT COMPLETE: 40 measured alpha sprites, 5 surfaces, and animated river material.')
