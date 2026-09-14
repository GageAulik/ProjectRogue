"""Author original pixel-stepped ice-shell and fragment materials for Rime Ward."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
destination = '/Game/Art/RimeWard'
unreal.EditorAssetLibrary.make_directory(destination)
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary

bubble_code = r'''
// Fixed pixel grid: outlines stay crisp while the glint phase moves smoothly.
float2 p = (floor(UV*float2(48,56))+.5)/float2(48,56)-.5;
float r = length(p);
float growth = .90+.10*saturate(Formation);
float edge = .46*growth;
float mask = step(r,edge);
float rim = step(edge-.032,r)*mask;
float outer = step(edge-.014,r)*mask;
float inner = step(edge-.060,r)*(1-rim)*mask;
float angle = atan2(p.y,p.x);
float glint = pow(saturate(cos(angle-Phase)),18)*step(edge-.074,r)*mask;
// Upper-left ice reflection and broad low-opacity facets suggest a hollow sphere.
float cap = step(.075, -p.x-p.y)*step(.27,r)*step(r,edge-.045);
float facet = step(.88,frac((p.x+p.y)*11))*step(.19,r)*step(r,edge-.052);
float detail = saturate(DetailStrength);
float3 color = lerp(float3(.15,.43,.65),float3(.58,.88,1),rim);
color = lerp(color,float3(.07,.20,.34),outer*.66);
color += detail*(glint*float3(.28,.35,.4)+cap*.08);
float opacity = mask*(rim*.66+inner*.13+detail*(.047+cap*.08+facet*.075+glint*.14));
// Full shell status remains immediately legible, even during formation or FX=0.
opacity *= .83+.17*saturate(Formation);
return float4(color,saturate(opacity));
'''
shard_code = r'''
float2 p=(floor(UV*float2(7,11))+.5)/float2(7,11)-.5;
float edge=abs(p.x)*1.15+abs(p.y)*.62;
float mask=step(edge,.32)*step(abs(p.y),.46);
float bright=step(0,-p.x-p.y*.38);
float3 color=lerp(float3(.12,.40,.61),float3(.65,.91,1),bright);
return float4(color,mask*saturate(Opacity));
'''

def author(name,code,parameters):
    material=unreal.load_asset(destination+'/'+name) or tools.create_asset(name,destination,unreal.Material,unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(material)
    material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('two_sided',True)
    material.set_editor_property('disable_depth_test',False)
    expression=lib.create_material_expression(material,unreal.MaterialExpressionCustom)
    inputs=[]
    for name in ['UV']+list(parameters):
        pin=unreal.CustomInput();pin.set_editor_property('input_name',name);inputs.append(pin)
    expression.set_editor_property('inputs',inputs)
    expression.set_editor_property('code',code)
    expression.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    uv=lib.create_material_expression(material,unreal.MaterialExpressionTextureCoordinate)
    assert lib.connect_material_expressions(uv,'',expression,'UV')
    for key,value in parameters.items():
        scalar=lib.create_material_expression(material,unreal.MaterialExpressionScalarParameter)
        scalar.set_editor_property('parameter_name',key);scalar.set_editor_property('default_value',value)
        assert lib.connect_material_expressions(scalar,'',expression,key)
    rgb=lib.create_material_expression(material,unreal.MaterialExpressionComponentMask)
    alpha=lib.create_material_expression(material,unreal.MaterialExpressionComponentMask)
    for key,value in {'r':True,'g':True,'b':True,'a':False}.items():rgb.set_editor_property(key,value)
    for key,value in {'r':False,'g':False,'b':False,'a':True}.items():alpha.set_editor_property(key,value)
    assert lib.connect_material_expressions(expression,'',rgb,'')
    assert lib.connect_material_expressions(expression,'',alpha,'')
    assert lib.connect_material_property(rgb,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(alpha,'',unreal.MaterialProperty.MP_OPACITY)
    lib.layout_material_expressions(material);lib.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    return material.get_path_name()

assets=[author('M_RimeWardBubble',bubble_code,{'Formation':1.,'DetailStrength':.45,'Phase':0.}),
        author('M_RimeWardShard',shard_code,{'Opacity':1.})]
(root/'Saved/RimeWardImport.json').write_text(json.dumps({'materials':assets,'pixel_grid':[48,56],
    'essential_outline_at_zero_effects':True,'depth_test':True,'rotation':'counterclockwise'},indent=2))
unreal.log('RIME WARD MATERIAL IMPORT COMPLETE')
