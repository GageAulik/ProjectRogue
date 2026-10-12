"""Create only the raw native sprite material with localized hero reveal."""
from pathlib import Path
import hashlib,json
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
DEST='/Game/Art/LobbyRestart/DimensionalPass'
NAME='M_DimensionalNativeSprite'
lib=unreal.MaterialEditingLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
protected=list((ROOT/'Content/Art/LobbyRestart/DimensionalPass').glob('T_*.uasset'))
protected += [ROOT/'Content/Art/LobbyRestart/DimensionalPass/M_DimensionalSprite.uasset',ROOT/'Content/Maps/LobbyRestart.umap']
def hashes():return {str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in protected if p.is_file()}
before=hashes()
texture=unreal.load_asset(DEST+'/T_DimensionalNativeMonument')
assert texture
mat=unreal.load_asset(DEST+'/'+NAME) or tools.create_asset(NAME,DEST,unreal.Material,unreal.MaterialFactoryNew())
assert mat
lib.delete_all_material_expressions(mat)
for k,v in dict(shading_model=unreal.MaterialShadingModel.MSM_UNLIT,blend_mode=unreal.BlendMode.BLEND_MASKED,two_sided=True,disable_depth_test=False,opacity_mask_clip_value=.5).items():mat.set_editor_property(k,v)
def node(cls):return lib.create_material_expression(mat,cls)
def scalar(name,value):
    n=node(unreal.MaterialExpressionScalarParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value);return n
def vector(name,value):
    n=node(unreal.MaterialExpressionVectorParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',unreal.LinearColor(*value));return n
def custom(code,inputs,kind):
    n=node(unreal.MaterialExpressionCustom);pins=[]
    for name in inputs:
        p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',kind)
    for name,(expr,out) in inputs.items():assert lib.connect_material_expressions(expr,out,n,name)
    return n
uv=node(unreal.MaterialExpressionTextureCoordinate)
mapped=custom('return float2(UOffset+UV.x*UScale,VOffset+UV.y*VScale);',{'UV':(uv,''),'UOffset':(scalar('UOffset',0),''),'VOffset':(scalar('VOffset',0),''),'UScale':(scalar('UScale',1),''),'VScale':(scalar('VScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample=node(unreal.MaterialExpressionTextureSampleParameter2D)
sample.set_editor_property('parameter_name','AtlasTexture');sample.set_editor_property('texture',texture)
assert lib.connect_material_expressions(mapped,'',sample,'UVs')
tint=vector('Tint',(1,1,1,1))
color=custom('return Base*Tint*EmissiveScale;',{'Base':(sample,'RGB'),'Tint':(tint,'RGB'),'EmissiveScale':(scalar('EmissiveScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
screen=node(unreal.MaterialExpressionScreenPosition);view=node(unreal.MaterialExpressionViewSize)
heroUV=vector('NativeHeroUV',(.5,.5,.024,.0575))
mask=custom('''
float cell=max(1,Pixels.x/max(1,NativeColumns));
int2 p=int2(floor(ScreenUV*Pixels.xy/cell));
int2 k=int2((p.x%4+4)%4,(p.y%4+4)%4);
static const float bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
float threshold=(bayer[k.y*4+k.x]+.5)/16.;
float distance=length((ScreenUV-HeroUV.xy)/max(float2(HeroUV.z,HeroRadiusY),float2(.00001,.00001)));
float localReveal=saturate(HeroReveal)*(1-smoothstep(.85,1.15,distance));
float coverage=lerp(1,saturate(HeroOpacity),localReveal);
return step(AlphaClip,Alpha)*step(threshold,saturate(TintAlpha*Opacity*coverage));
''',{'ScreenUV':(screen,'ViewportUV'),'Pixels':(view,''),'NativeColumns':(scalar('RevealNativeColumns',640),''),'Alpha':(sample,'A'),'AlphaClip':(scalar('AlphaClip',.5),''),'TintAlpha':(tint,'A'),'Opacity':(scalar('Opacity',1),''),'HeroUV':(heroUV,'RGB'),'HeroRadiusY':(heroUV,'A'),'HeroReveal':(scalar('NativeHeroReveal',0),''),'HeroOpacity':(scalar('NativeHeroOpacity',.28),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_property(mask,'',unreal.MaterialProperty.MP_OPACITY_MASK)
lib.layout_material_expressions(mat);lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
after=hashes();assert before==after,'Protected historical material/map/texture changed'
report=dict(material=DEST+'/'+NAME,import_executed=True,protected_unchanged=True,protected_before=before,protected_after=after,raw_white_tint=True,emissive_gain=1,depth_test=True,two_sided=True,whole_prop_fade_disabled_by_native_runtime=True,reveal='Small character-centered elliptic screen region only; stable4x4 Bayer at native screen cells. Outside region opaque native artwork remains unchanged.',scope='Material graph/import only. Compiled GPU shader and actual character/art overlap require fresh game review.')
out=ROOT/'Saved/Validation/DimensionalPass-20261009/NativeRenderedImport/Native-Material-Report.json'
out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
unreal.log('DIMENSIONAL_NATIVE_MATERIAL_IMPORTED')
