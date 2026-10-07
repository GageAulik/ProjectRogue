"""Import three original code-native coarse effect materials; no raster sources change.

The river draws one union of at most 64 live trail capsules. Intersection alpha
is evaluated once, and the visual flow is independent of offensive cadence.
Run only inside Unreal's Python commandlet, while no other editor is using assets.
"""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
folder = '/Game/Art/SpellEffects'
unreal.EditorAssetLibrary.make_directory(folder)

def material(name):
    m = unreal.load_asset(folder + '/' + name) or tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(m)
    for k, v in dict(shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
                     blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
                     two_sided=True, disable_depth_test=False).items():
        m.set_editor_property(k, v)
    return m

def node(m, cls):
    return lib.create_material_expression(m, cls)

def scalar(m, name, value):
    n = node(m, unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('default_value', value)
    return n

def vector(m, name, value):
    n = node(m, unreal.MaterialExpressionVectorParameter)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('default_value', unreal.LinearColor(*value))
    return n

def custom(m, code, inputs, output):
    n = node(m, unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        p = unreal.CustomInput()
        p.set_editor_property('input_name', name)
        pins.append(p)
    n.set_editor_property('inputs', pins)
    n.set_editor_property('code', code)
    n.set_editor_property('output_type', output)
    for name, (expression, pin) in inputs.items():
        assert lib.connect_material_expressions(expression, pin, n, name)
    return n

def outputs(m, rgba):
    rgb = node(m, unreal.MaterialExpressionComponentMask)
    for k, v in dict(r=True, g=True, b=True, a=False).items():
        rgb.set_editor_property(k, v)
    alpha = node(m, unreal.MaterialExpressionComponentMask)
    for k, v in dict(r=False, g=False, b=False, a=True).items():
        alpha.set_editor_property(k, v)
    assert lib.connect_material_expressions(rgba, '', rgb, '')
    assert lib.connect_material_expressions(rgba, '', alpha, '')
    assert lib.connect_material_property(rgb, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
    lib.layout_material_expressions(m)
    lib.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_loaded_asset(m)

m = material('M_MoltenRiver')
inputs = dict(Position=(node(m, unreal.MaterialExpressionWorldPosition), ''),
              Origin=(vector(m, 'Origin', (0, 0, 0, 0)), 'RGB'),
              LogicalOffset=(vector(m, 'LogicalOffset', (0, 0, 0, 0)), 'RGB'),
              Count=(scalar(m, 'Count', 0), ''), Phase=(scalar(m, 'Phase', 0), ''),
              Strength=(scalar(m, 'Strength', 1), ''))
for i in range(64):
    # Split endpoint XY pairs because RGB and Alpha are separate material pins.
    s = vector(m, 'Segment' + str(i), (0, 0, 0, 0))
    inputs['S' + str(i)] = (s, 'RGB')
    inputs['Y' + str(i)] = (s, 'A')
    inputs['D' + str(i)] = (vector(m, 'SegmentData' + str(i), (1, 0, 0, 0)), 'RGB')

code = '''
// Ground sampling uses a six-world-unit stepped cell, stable through rebasing.
float2 world=Position.xy+LogicalOffset.xy;
float2 p=(floor(world/6)+.5)*6-(Origin.xy+LogicalOffset.xy);
float field=0, radial=1, along=0;
'''
for i in range(64):
    code += f'''
if(Count>{i + .5} && D{i}.y>0) {{
    float2 a=S{i}.xy, b=float2(S{i}.z,Y{i}), ab=b-a;
    float2 lo=min(a,b)-D{i}.x, hi=max(a,b)+D{i}.x;
    [branch] if(all(p>=lo)&&all(p<=hi)) {{
        float t=saturate(dot(p-a,ab)/max(dot(ab,ab),.001));
        float d=length(p-a-t*ab), f=saturate((D{i}.x-d)/6)*D{i}.y;
        if(f>field) {{field=f;radial=d/max(D{i}.x,1);along=D{i}.z+t*length(ab);}}
    }}
}}
'''
code += '''
float grain=frac(sin(dot(floor(world/6),float2(12.9898,78.233)))*43758.5453);
float surge=.5+.5*sin((along-Phase*130)/58);
float molten=step(radial,.72);
float3 cooled=lerp(float3(.055,.034,.020),float3(.15,.074,.024),step(.56,grain));
float3 lava=lerp(float3(.52,.050,.004),float3(.95,.23,.020),step(.36,grain+.24*surge));
lava=lerp(lava,float3(1,.52,.055),step(.91,surge)*step(.64,grain)*step(radial,.42));
float3 color=lerp(cooled,lava,molten);
return float4(color,field*Strength*lerp(.76,.61,molten));
'''
outputs(m, custom(m, code, inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT4))

m = material('M_PowerThread')
inputs = dict(UV=(node(m, unreal.MaterialExpressionTextureCoordinate), ''),
              Tint=(vector(m, 'Tint', (1, 1, 1, 1)), 'RGB'),
              Opacity=(vector(m, 'Tint', (1, 1, 1, 1)), 'A'),
              Phase=(scalar(m, 'Phase', 0), ''), School=(scalar(m, 'School', 0), ''))
code = '''
float2 p=(min(floor(saturate(UV)*float2(64,8)),float2(63,7))+.5)/float2(64,8);
float x=p.x, bend=0;
if(School<.5)bend=(frac(sin(floor(x*16)*21+floor(Phase*9)*7)*913.71)-.5)*.22;
else if(School>2.5&&School<3.5)bend=sin(x*19-Phase*4)*.09;
else bend=sin(x*12+Phase*3)*.05;
float body=step(abs(p.y-.5-bend),School<.5?.12:.19);
float core=step(abs(p.y-.5-bend),.065);
float ends=saturate(min(x,1-x)*24);
float3 color=lerp(Tint,min(1,Tint*.6+float3(.55,.55,.55)),core*.72);
return float4(color,body*ends*Opacity);
'''
outputs(m, custom(m, code, inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT4))

m = material('M_PowerContour')
tint = vector(m, 'Tint', (1, 1, 1, 1))
inputs = dict(UV=(node(m, unreal.MaterialExpressionTextureCoordinate), ''),
              Tint=(tint, 'RGB'), Opacity=(tint, 'A'), Width=(scalar(m, 'Width', .035), ''),
              Phase=(scalar(m, 'Phase', 0), ''), Progress=(scalar(m, 'Progress', 0), ''))
code = '''
float2 p=(min(floor(saturate(UV)*64),63)+.5)/64;
float r=length(p-.5),w=max(1.5/64,Width);
float rim=step(.495-w,r)*step(r,.495);
// This is the moving attack itself: one clean rim, no duplicated creature bodies.
float interior=step(r,.495-w)*.025;
return float4(Tint,(rim+interior)*Opacity);
'''
outputs(m, custom(m, code, inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT4))

report = dict(materials=[folder + '/' + n for n in ('M_MoltenRiver', 'M_PowerThread', 'M_PowerContour')],
              raster_sources_changed=False, river_capsule_limit=64, river_render_surfaces=1,
              river_flow_units_per_second=130, visual_sample_hz=9,
              thread_grid=[64, 8], contour_grid=[64, 64],
              acceptance='Requires actual game-rendered captures; import success is not visual approval')
(root / 'Saved/PowerPresentationImport.json').write_text(json.dumps(report, indent=2) + '\n')
unreal.log('POWER PRESENTATION IMPORT COMPLETE')
