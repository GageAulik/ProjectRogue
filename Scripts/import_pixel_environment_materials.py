"""Pixel-coherent production ground, water and sanctuary light materials.

Only render sampling changes. All world scales, eight-second light loops, depth
testing, actor anchors and existing runtime parameter names are retained.
"""
from pathlib import Path
import json, unreal
ROOT=Path(unreal.Paths.project_dir()).resolve()
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.MaterialEditingLibrary
records=[]

def material(path,translucent=False):
    folder,name=path.rsplit('/',1)
    mat=unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT if translucent else unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property('disable_depth_test',False)
    return mat

def node(mat,cls):return lib.create_material_expression(mat,cls)
def scalar(mat,name,value):
    n=node(mat,unreal.MaterialExpressionScalarParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value);return n
def vector(mat,name,value):
    n=node(mat,unreal.MaterialExpressionVectorParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',unreal.LinearColor(*value));return n
def connect(a,out,b,pin):assert lib.connect_material_expressions(a,out,b,pin)
def custom(mat,code,typ,inputs):
    n=node(mat,unreal.MaterialExpressionCustom);pins=[]
    for name in inputs:
        p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',typ)
    for name,(a,out) in inputs.items():connect(a,out,n,name)
    return n
def finish(mat):
    lib.layout_material_expressions(mat);lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
    records.append(mat.get_path_name())

def ground(name,texture,water=False,overlay=False):
    mat=material('/Game/Art/Environment/'+name,overlay)
    position=node(mat,unreal.MaterialExpressionWorldPosition)
    tint=vector(mat,'Tint',(1,1,1,1));scale=scalar(mat,'WorldUVScale',1/384)
    inputs={'Position':(position,''),'Scale':(scale,'')}
    code='return Position.xy*Scale;'
    if water:
        clock=node(mat,unreal.MaterialExpressionTime);inputs['Clock']=(clock,'')
        code='float2 p=(floor(Position.xy/3)+.5)*3; float2 uv=p*Scale; uv+=float2(sin(uv.y*24+Clock*.8),cos(uv.x*21-Clock*.6))*.012+float2(0,Clock*.004); return (floor(uv*128)+.5)/128;'
    mapped=custom(mat,code,unreal.CustomMaterialOutputType.CMOT_FLOAT2,inputs)
    sample=node(mat,unreal.MaterialExpressionTextureSampleParameter2D)
    sample.set_editor_property('parameter_name','GroundTexture')
    sample.set_editor_property('texture',unreal.load_asset('/Game/Art/Environment/'+texture))
    connect(mapped,'',sample,'UVs')
    color=node(mat,unreal.MaterialExpressionMultiply);connect(sample,'RGB',color,'A');connect(tint,'',color,'B')
    final=color
    if not water:
        # Coarse paving has broad bright facets. Keep it behind actors and cast
        # warnings in the visual hierarchy without smoothing the pixel shapes.
        final=node(mat,unreal.MaterialExpressionMultiply)
        connect(color,'',final,'A');connect(scalar(mat,'GroundReadability',.70),'',final,'B')
    if water:
        sheen=custom(mat,'float2 p=(floor(Position.xy/3)+.5)*3; float w=sin(p.x*.028+p.y*.017-Clock*1.2)*sin(p.y*.039+Clock*.8); return .86+floor(pow(saturate(w),8)*3)/3*.27;',unreal.CustomMaterialOutputType.CMOT_FLOAT1,{'Position':(position,''),'Clock':(clock,'')})
        final=node(mat,unreal.MaterialExpressionMultiply);connect(color,'',final,'A');connect(sheen,'',final,'B')
    assert lib.connect_material_property(final,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if overlay:
        uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
        opacity=custom(mat,'float2 p=(floor(Position.xy/3)+.5)*3; float2 e=min(UV,1-UV); float edge=min(e.x,e.y); float n=sin(p.x*.041+sin(p.y*.023))*sin(p.y*.053); float fade=smoothstep(0,max(.01,Feather),edge+n*.018); return floor(fade*5+.001)/5*Alpha;',unreal.CustomMaterialOutputType.CMOT_FLOAT1,{'UV':(uv,''),'Position':(position,''),'Feather':(scalar(mat,'EdgeFeather',.12),''),'Alpha':(tint,'A')})
        assert lib.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
    finish(mat)

def analytic(path,code,gold=False):
    mat=material(path,True);uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
    clock=node(mat,unreal.MaterialExpressionTime)
    tint=vector(mat,'Tint',(1,.64,.12,1) if gold else (.5,.5,.3,.5))
    opacity=custom(mat,code,unreal.CustomMaterialOutputType.CMOT_FLOAT1,{'UV':(uv,''),'Clock':(clock,'')})
    tinted=node(mat,unreal.MaterialExpressionMultiply);connect(opacity,'',tinted,'A');connect(tint,'A',tinted,'B')
    assert lib.connect_material_property(tint,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(tinted,'',unreal.MaterialProperty.MP_OPACITY)
    finish(mat)


def contact_shadow():
    # This material's historical folder is misleading: normal sanctuary and
    # expedition props use it too. Its mesh is an unrotated XY plane, so world
    # bounds supply the real footprint without changing runtime parameters.
    mat=material('/Game/Art/ArtPreview/M_ArtPreviewShadow',True)
    uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
    bounds=node(mat,unreal.MaterialExpressionObjectBounds)
    tint=vector(mat,'Tint',(.012,.018,.018,.30))
    opacity=custom(mat,r'''
// ObjectBounds are world half-extents. Odd grid dimensions keep the peak
// centered, while each sample covers approximately three world units.
float2 cells=max(float2(3,3),floor(abs(Bounds.xy)/max(1,PixelStep))*2+1);
float2 p=(floor(UV*cells)+.5)/cells*2-1;
float f=saturate(1-dot(p,p));
return f*f*f;
''',unreal.CustomMaterialOutputType.CMOT_FLOAT1,
        {'UV':(uv,''),'Bounds':(bounds,''),'PixelStep':(scalar(mat,'PixelStep',3),'')})
    tinted=node(mat,unreal.MaterialExpressionMultiply)
    connect(opacity,'',tinted,'A');connect(tint,'A',tinted,'B')
    assert lib.connect_material_property(tint,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(tinted,'',unreal.MaterialProperty.MP_OPACITY)
    finish(mat)

ground('M_EnvironmentGround','T_Paving')
ground('M_EnvironmentOverlay','T_Path',overlay=True)
ground('M_StyxWater','T_Riverbed',water=True)
analytic('/Game/Art/Environment/M_SiteHalo','float2 p=(floor(UV*64)+.5)/64*2-1; float r=length(p); return step(abs(r-.88),.025);')
analytic('/Game/Art/SanctuaryUpgrades/M_GoldenDescent',r'''
float t=Clock*6.2831853/8;
float2 p=(floor(UV*float2(72,160))+.5)/float2(72,160);
float width=lerp(.38,.29,p.y); float x=(p.x-.5)/width;
float body=floor(saturate(1-abs(x))*4)/4;
float rays=step(.72,sin(p.x*61+sin(t)*.35))*.14;
rays+=step(.90,sin(p.x*101-sin(t+1)*.40))*.16;
float envelope=smoothstep(0,.09,p.y)*(1-smoothstep(.88,1,p.y));
float beam=body*(.10+rays)*envelope*(.84+.16*sin(t+2));
float motes=0;
for(int i=0;i<13;++i){float seed=frac(sin(i*19.27+4)*43758.54);float xx=.22+seed*.56;
float yy=frac(p.y-Clock/8+seed);float dx=abs(p.x-xx);float dy=abs(yy-.5);
motes+=step(dx,.007)*step(dy,.010)*.32*body*envelope;}
return floor(saturate(beam+motes)*24)/24;
''',gold=True)
analytic('/Game/Art/SanctuaryUpgrades/M_GoldenGround',r'''
float2 p=(floor(UV*80)+.5)/80*2-1;float r=length(p);float t=Clock*6.2831853/8;
float rings=step(abs(r-.78),.024)*.62;
rings+=step(abs(r-.68),.018)*.28;
float angle=atan2(p.y,p.x);float ticks=step(.95,cos(angle*16))*step(.69,r)*step(r,.77)*.65;
float haze=floor(pow(saturate(1-r),2)*5)/5*(.19+.025*sin(t));
return saturate(rings+ticks+haze);
''',gold=True)
contact_shadow()
(ROOT/'Saved/PixelEnvironmentMaterialImport.json').write_text(json.dumps(records,indent=2))
unreal.log('PIXEL ENVIRONMENT MATERIAL IMPORT COMPLETE: '+str(len(records))+' materials.')
