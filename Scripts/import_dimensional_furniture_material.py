"""Independent material for fixed-guide dimensional furniture; Unreal only.

Reuses existing original64px native surfaces without modifying them. Creates
only DimensionalPass/M_DimensionalFurniture. Geometry supplies projection;
no whole-object front elevation, perspective warp or inherited lighting wash.
"""
from pathlib import Path
import json
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
DEST='/Game/Art/LobbyRestart/DimensionalPass'
NAME='M_DimensionalFurniture'
lib=unreal.MaterialEditingLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(DEST)
texture=unreal.load_asset('/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMerchantWood64')
assert texture
mat=unreal.load_asset(DEST+'/'+NAME) or tools.create_asset(NAME,DEST,unreal.Material,unreal.MaterialFactoryNew())
assert mat
lib.delete_all_material_expressions(mat)
for key,value in dict(shading_model=unreal.MaterialShadingModel.MSM_UNLIT,blend_mode=unreal.BlendMode.BLEND_MASKED,two_sided=True,disable_depth_test=False,opacity_mask_clip_value=.5).items():
    mat.set_editor_property(key,value)

def node(cls):return lib.create_material_expression(mat,cls)
def wire(a,out,b,pin):assert lib.connect_material_expressions(a,out,b,pin),(a.get_class().get_name(),out,pin)
def scalar(name,value):
    n=node(unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name',name)
    n.set_editor_property('default_value',value)
    return n
def vector(name,value):
    n=node(unreal.MaterialExpressionVectorParameter)
    n.set_editor_property('parameter_name',name)
    n.set_editor_property('default_value',unreal.LinearColor(*value))
    return n
def custom(code,inputs,kind):
    n=node(unreal.MaterialExpressionCustom)
    pins=[]
    for name in inputs:
        p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
    n.set_editor_property('inputs',pins)
    n.set_editor_property('code',code)
    n.set_editor_property('output_type',kind)
    for name,(expr,out) in inputs.items():wire(expr,out,n,name)
    return n

uv=node(unreal.MaterialExpressionTextureCoordinate)
sample=node(unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name','AtlasTexture')
sample.set_editor_property('texture',texture)
wire(uv,'',sample,'UVs')
tint=vector('Tint',(1,1,1,1))
face=node(unreal.MaterialExpressionVertexColor)
color=custom('return Base*Tint*Face.rgb*EmissiveScale;',{'Base':(sample,'RGB'),'Tint':(tint,'RGB'),'Face':(face,''),'EmissiveScale':(scalar('EmissiveScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
screen=node(unreal.MaterialExpressionScreenPosition)
view=node(unreal.MaterialExpressionViewSize)
mask=custom('''
float cell=max(1,Pixels.x/max(1,NativeColumns));
int2 p=int2(floor(ScreenUV*Pixels.xy/cell));
int2 k=int2((p.x%4+4)%4,(p.y%4+4)%4);
static const float bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
float threshold=(bayer[k.y*4+k.x]+.5)/16.;
return step(.5,Alpha)*step(threshold,saturate(Fade));
''',{'ScreenUV':(screen,'ViewportUV'),'Pixels':(view,''),'NativeColumns':(scalar('RevealNativeColumns',640),''),'Alpha':(sample,'A'),'Fade':(scalar('ForegroundVisibility',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_property(mask,'',unreal.MaterialProperty.MP_OPACITY_MASK)
lib.layout_material_expressions(mat)
lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
report=dict(material=DEST+'/'+NAME,status='Imported; compiled-shader and actual game appearance still require render review',default_texture='/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMerchantWood64',existing_texture_assets_modified=False,texture_policy='Existing original native64px nearest/no-mip sources, geometry UV150worldunits per tile =2.34375worldunits per texel',native_source_reauthored=False,geometry_role='Exact fixed-guide complete meshes provide structural projection; material does not reshape edges',color='Unlit textureRGB*TintRGB*vertexRGB*EmissiveScale; default gains1',depth_test=True,two_sided=True,foreground_reveal='ForegroundVisibility drives stable4x4 Bayer at viewportWidth/640 screen cells',parameters=['AtlasTexture','Tint','EmissiveScale','ForegroundVisibility','RevealNativeColumns'])
out=ROOT/'Saved/Validation/DimensionalPass-20261009/Import'
out.mkdir(parents=True,exist_ok=True)
(out/'Furniture-Material-Report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
unreal.log('DIMENSIONAL_FURNITURE_MATERIAL_IMPORTED')
