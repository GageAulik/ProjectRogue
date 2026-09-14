"""Import the altar and author looping golden-light materials for the sanctuary."""
from pathlib import Path
import json, hashlib, unreal
ROOT=Path(unreal.Paths.project_dir()).resolve(); ART=ROOT/'ArtSource/SanctuaryUpgrades'
DEST='/Game/Art/SanctuaryUpgrades'; tools=unreal.AssetToolsHelpers.get_asset_tools(); lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
task=unreal.AssetImportTask(); task.filename=str(ART/'BlessingAltar.png'); task.destination_path=DEST
task.destination_name='T_BlessingAltar'; task.automated=task.save=task.replace_existing=True
tools.import_asset_tasks([task]); texture=unreal.load_asset(DEST+'/T_BlessingAltar'); assert texture
for key,value in dict(filter=unreal.TextureFilter.TF_BILINEAR,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
    address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items(): texture.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(texture)

def analytic(name,code):
    path=DEST+'/'+name
    mat=unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True);mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('disable_depth_test',False)
    uv=lib.create_material_expression(mat,unreal.MaterialExpressionTextureCoordinate)
    clock=lib.create_material_expression(mat,unreal.MaterialExpressionTime)
    tint=lib.create_material_expression(mat,unreal.MaterialExpressionVectorParameter)
    tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(1.,.64,.12,1.))
    node=lib.create_material_expression(mat,unreal.MaterialExpressionCustom)
    pins=[]
    for name in ('UV','Clock'):
        p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
    node.set_editor_property('inputs',pins);node.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    node.set_editor_property('code',code)
    assert lib.connect_material_expressions(uv,'',node,'UV'); assert lib.connect_material_expressions(clock,'',node,'Clock')
    opacity=lib.create_material_expression(mat,unreal.MaterialExpressionMultiply)
    assert lib.connect_material_expressions(node,'',opacity,'A');assert lib.connect_material_expressions(tint,'A',opacity,'B')
    assert lib.connect_material_property(tint,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
    lib.layout_material_expressions(mat);lib.recompile_material(mat);assert unreal.EditorAssetLibrary.save_loaded_asset(mat)

# Every temporal term repeats after eight seconds, including the falling motes.
analytic('M_GoldenDescent',r'''
float t=Clock*6.2831853/8;
float2 p=floor(UV*float2(160,360))/float2(160,360);
float width=lerp(.38,.29,p.y);float x=(p.x-.5)/width;
float body=pow(saturate(1-abs(x)),2.6);
float rays=pow(saturate(sin(p.x*77+sin(t)*.35)),12)*.30;
rays+=pow(saturate(sin(p.x*131-sin(t+1)*.40)),22)*.22;
float envelope=smoothstep(0,.09,p.y)*(1-smoothstep(.88,1,p.y));
float beam=body*(.10+rays)*envelope*(.84+.16*sin(t+2));
float motes=0;
for(int i=0;i<13;++i){float seed=frac(sin(i*19.27+4)*43758.54);float xx=.22+seed*.56;
float yy=frac(p.y-Clock/8+seed);float dx=abs(p.x-xx);float dy=abs(yy-.5);
motes+=step(dx,.0025)*step(dy,.006)*.32*body*envelope;}
return saturate(beam+motes);
''')
analytic('M_GoldenGround',r'''
float2 p=floor(UV*160)/160*2-1;float r=length(p);float t=Clock*6.2831853/8;
float aa=max(fwidth(r),.006);float rings=(1-smoothstep(.009,.009+aa,abs(r-.78)))*.62;
rings+=(1-smoothstep(.006,.006+aa,abs(r-.68)))*.28;
float angle=atan2(p.y,p.x);float ticks=step(.965,cos(angle*16))*step(.69,r)*step(r,.77)*.65;
float haze=pow(saturate(1-r),2)*(.19+.025*sin(t));
return saturate(rings+ticks+haze);
''')
(ROOT/'Saved/SanctuaryUpgradeAssetImport.json').write_text(json.dumps(dict(altar_sha256=hashlib.sha256((ART/'BlessingAltar.png').read_bytes()).hexdigest(),
    assets=[DEST+'/T_BlessingAltar',DEST+'/M_GoldenDescent',DEST+'/M_GoldenGround']),indent=2))
unreal.log('SANCTUARY UPGRADE ART IMPORT COMPLETE')
