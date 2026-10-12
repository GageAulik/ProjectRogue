"""Import ready dimensional assets and their independent masked sprite material.

Execute inside Unreal only when requested by root. Optional command-line
-DimensionalImportOnly=Monument (comma separated names) limits texture import.
No old texture/material/map/CPP is modified by this script.
"""
from pathlib import Path
import json,hashlib,re,sys
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
ART=ROOT/'ArtSource/LobbyRestart/DimensionalPass'
DEST='/Game/Art/LobbyRestart/DimensionalPass'
MANIFEST=ART/'Dimensional-Art-Manifest.json'
data=json.loads(MANIFEST.read_text(encoding='utf-8'))
command=unreal.SystemLibrary.get_command_line()
selected=re.search(r'(?:^|\s)-DimensionalImportOnly=([^\s]+)',command,re.I)
names={v.strip() for v in selected.group(1).strip('"').split(',')} if selected else None
entries=[e for e in data['textures'] if names is None or e['name'] in names]
assert entries,'No prepared dimensional assets matched import selection'
if names:assert names=={e['name'] for e in entries},'Requested asset missing from prepared manifest'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
tasks=[]
for entry in entries:
    p=ART/entry['production'];assert p.is_file() and hashlib.sha256(p.read_bytes()).hexdigest()==entry['production_sha256']
    assert entry['asset'].startswith(DEST+'/T_Dimensional')
    task=unreal.AssetImportTask()
    for key,value in dict(filename=str(p),destination_path=DEST,destination_name=entry['asset'].rsplit('/',1)[-1],automated=True,replace_existing=True,save=True).items():task.set_editor_property(key,value)
    tasks.append(task)
tools.import_asset_tasks(tasks)
textures={}
for entry in entries:
    texture=unreal.load_asset(entry['asset']);assert texture,entry['asset']
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,srgb=True,never_stream=True,address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    textures[entry['name']]=texture

def node(mat,cls):return lib.create_material_expression(mat,cls)
def wire(a,out,b,pin):assert lib.connect_material_expressions(a,out,b,pin),(str(a.get_class().get_name()),out,pin)
def scalar(mat,name,value):
    n=node(mat,unreal.MaterialExpressionScalarParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value);return n
def vector(mat,name,value):
    n=node(mat,unreal.MaterialExpressionVectorParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',unreal.LinearColor(*value));return n
def custom(mat,code,inputs,kind):
    n=node(mat,unreal.MaterialExpressionCustom);pins=[]
    for name in inputs:
        p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',kind)
    for name,(expr,out) in inputs.items():wire(expr,out,n,name)
    return n

material_path=DEST+'/M_DimensionalSprite'
mat=unreal.load_asset(material_path) or tools.create_asset('M_DimensionalSprite',DEST,unreal.Material,unreal.MaterialFactoryNew())
assert mat
lib.delete_all_material_expressions(mat)
for key,value in dict(shading_model=unreal.MaterialShadingModel.MSM_UNLIT,blend_mode=unreal.BlendMode.BLEND_MASKED,two_sided=True,disable_depth_test=False,opacity_mask_clip_value=.5).items():mat.set_editor_property(key,value)
uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
mapped=custom(mat,'return float2(UOffset+UV.x*UScale,VOffset+UV.y*VScale);',{'UV':(uv,''),'UOffset':(scalar(mat,'UOffset',0),''),'VOffset':(scalar(mat,'VOffset',0),''),'UScale':(scalar(mat,'UScale',1),''),'VScale':(scalar(mat,'VScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT2)
sample=node(mat,unreal.MaterialExpressionTextureSampleParameter2D);sample.set_editor_property('parameter_name','AtlasTexture');sample.set_editor_property('texture',next(iter(textures.values())));wire(mapped,'',sample,'UVs')
tint=vector(mat,'Tint',(1,1,1,1))
color=custom(mat,'return Base*Tint*EmissiveScale;',{'Base':(sample,'RGB'),'Tint':(tint,'RGB'),'EmissiveScale':(scalar(mat,'EmissiveScale',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT3)
assert lib.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
screen=node(mat,unreal.MaterialExpressionScreenPosition)
view_cls=getattr(unreal,'MaterialExpressionViewSize',None)
view=node(mat,view_cls) if view_cls else vector(mat,'ViewportPixels',(1920,1080,0,0))
view_out='' if view_cls else 'RGB'
# Tint.a follows URogueArtSpriteComponent::SetTint during foreground reveal.
# A stable4x4 pattern in native-sized screen cells keeps surviving fragments
# opaque/depth-writing; it never turns the baked art into a translucent wash.
code='''
float cell=max(1,Pixels.x/max(1,NativeColumns));
int2 p=int2(floor(ScreenUV*Pixels.xy/cell));
int2 k=int2((p.x%4+4)%4,(p.y%4+4)%4);
static const float bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
float threshold=(bayer[k.y*4+k.x]+.5)/16.;
return step(AlphaClip,Alpha)*step(threshold,saturate(TintAlpha*Opacity));
'''
mask=custom(mat,code,{'ScreenUV':(screen,'ViewportUV'),'Pixels':(view,view_out),'NativeColumns':(scalar(mat,'RevealNativeColumns',640),''),'Alpha':(sample,'A'),'AlphaClip':(scalar(mat,'AlphaClip',.5),''),'TintAlpha':(tint,'A'),'Opacity':(scalar(mat,'Opacity',1),'')},unreal.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_property(mask,'',unreal.MaterialProperty.MP_OPACITY_MASK)
lib.layout_material_expressions(mat);lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
report=dict(manifest=str(MANIFEST),manifest_sha256=hashlib.sha256(MANIFEST.read_bytes()).hexdigest(),textures=[dict(name=e['name'],asset=e['asset'],production_sha256=e['production_sha256'],native_dimensions=e['native_dimensions'],ground_pivot_uv=e['ground_pivot_uv']) for e in entries],material=material_path,independent_material=True,default_tint=[1,1,1,1],default_emissive_scale=1.,blend='masked',two_sided=True,depth_test=True,alpha_preserved_in_texture=True,draw_alpha_threshold=.5,foreground_reveal='Tint.a*Opacity controls stable4x4 Bayer coverage at viewportWidth/640 cells; surviving fragments stay opaque',uses_actual_view_size=bool(view_cls),viewport_fallback_parameter='ViewportPixels' if not view_cls else None,parameters=['AtlasTexture','Tint','EmissiveScale','UOffset','VOffset','UScale','VScale','AlphaClip','Opacity','RevealNativeColumns'],bounded_local_lighting_receiver=False,lighting_note='Retained baked color only; runtime ground/contact light remains independent. No inherited cool wash, global gain or UV perspective warp.',old_stage_assets_modified=False,validation_scope='Import/material construction executed. Source-angle, compiled shader/render, actual alpha occlusion and gameplay acceptance require root validation.')
out=ROOT/'Saved/Validation/ApprovedConcept-20261009/DimensionalPass/Import';out.mkdir(parents=True,exist_ok=True);(out/'Import-Report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
unreal.log('DIMENSIONAL_LOBBY_ASSETS_IMPORTED '+','.join(e['name'] for e in entries))
