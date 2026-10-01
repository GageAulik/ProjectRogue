"""Author Ashen Dunes' geometry-driven warning material; no raster source edits.

Run with Unreal's Python editor commandlet. This creates M_DunesWarning; the
companion import_warning_material.py gives Shores the same boundary-and-fill
language. Runtime footprints and Presentation/Progress use gameplay clocks.
"""
import os
import unreal

DEST = '/Game/Art/AshenDunes'
NAME = 'M_DunesWarning'
# Set a complete package path to author the Causeway ribbon as its own asset.
TARGET = os.environ.get('ROGUE_WARNING_MATERIAL_TARGET', f'{DEST}/{NAME}').rstrip('/')
if not TARGET.startswith('/Game/') or '.' in TARGET:
    raise ValueError('ROGUE_WARNING_MATERIAL_TARGET must be a /Game/path/Material package path')
DEST, NAME = TARGET.rsplit('/', 1)
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
mat = unreal.load_asset(f'{DEST}/{NAME}')
if not mat:
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, DEST, unreal.Material, unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided', True)
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('disable_depth_test', False)


def node(cls):
    return lib.create_material_expression(mat, cls)


def scalar(name, value):
    result = node(unreal.MaterialExpressionScalarParameter)
    result.set_editor_property('parameter_name', name)
    result.set_editor_property('default_value', value)
    return result


def vector(name, value):
    result = node(unreal.MaterialExpressionVectorParameter)
    result.set_editor_property('parameter_name', name)
    result.set_editor_property('default_value', unreal.LinearColor(*value))
    return result


inputs = {
    'Position': node(unreal.MaterialExpressionWorldPosition),
    'Origin': node(unreal.MaterialExpressionObjectPositionWS),
    'Facing': vector('ShapeFacing', (1, 0, 0, 0)),
    'HeadPosition': vector('HeadPosition', (0, 0, 0, 0)),
    'ActiveColor': vector('ActiveColor', (.94, .44, .12, 1)),
}
for name, value in [
    ('ShapeKind', 0), ('Width', 206), ('Height', 206), ('Radius', 100),
    ('InnerRadius', 0), ('HalfLength', 100), ('HalfWidth', 30),
    ('HalfAngle', .55), ('Progress', 0), ('Presentation', 0),
    ('DunesStyle', 1), ('SegmentCount', 0), ('RibbonLength', 200), ('RoundedEnds', 0),
    ('PixelStep', 2), ('ImpactStrength', 0),
    ('ActiveStyle', 0), ('WaveInner', 140), ('WaveOuter', 163),
    ('CustomActivePresentation', 0), ('ActiveFillOpacity', .18), ('ActiveEdgeOpacity', .87),
]:
    inputs[name] = scalar(name, value)
for index in range(16):
    # VectorParameter's default output is RGB. Preserve endpoint B.y in alpha.
    parameter = vector(f'Segment{index}', (0, 0, 0, 0))
    rgba = node(unreal.MaterialExpressionAppendVector)
    assert lib.connect_material_expressions(parameter, '', rgba, 'A')
    assert lib.connect_material_expressions(parameter, 'A', rgba, 'B')
    inputs[f'Segment{index}'] = rgba

effect = node(unreal.MaterialExpressionCustom)
pins = []
for name in inputs:
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', name)
    pins.append(pin)
effect.set_editor_property('inputs', pins)
effect.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT4)
effect.set_editor_property('code', r'''
struct FFootprint
{
    float SegmentDistance(float2 p, float4 segment, float halfWidth, float roundedEnds)
    {
        float2 along=segment.zw-segment.xy;
        float len=length(along);
        if(len<.001)return length(p-segment.xy)-halfWidth;
        along/=len;
        float2 delta=p-(segment.xy+segment.zw)*.5;
        float2 local=float2(dot(delta,along),dot(delta,float2(-along.y,along.x)));
        if(roundedEnds>.5)return length(float2(max(abs(local.x)-len*.5,0),local.y))-halfWidth;
        float2 q=abs(local)-float2(len*.5,halfWidth);
        return length(max(q,0))+min(max(q.x,q.y),0);
    }
    float UnionDistance(float2 p, float4 segments[16], int count, float halfWidth, float roundedEnds)
    {
        float closest=1000000;
        [loop] for(int i=0;i<count;i++)closest=min(closest,SegmentDistance(p,segments[i],halfWidth,roundedEnds));
        return closest;
    }
};
FFootprint geometry;
float4 segments[16]={Segment0,Segment1,Segment2,Segment3,Segment4,Segment5,Segment6,Segment7,
    Segment8,Segment9,Segment10,Segment11,Segment12,Segment13,Segment14,Segment15};
int count=clamp((int)SegmentCount,0,16);
float2 delta=Position.xy-Origin.xy;
float2 p=float2(dot(delta,Facing.xy),dot(delta,float2(-Facing.y,Facing.x)));
// Coarse, stable two-world-unit clusters. Only the drawn edge is quantized.
float pixel=max(1,PixelStep);p=(floor(p/pixel)+.5)*pixel;
float r=length(p), d=r-Radius;
if(count>0)d=geometry.UnionDistance(p,segments,count,HalfWidth,RoundedEnds);
else if(ShapeKind>.5 && ShapeKind<1.5)d=max(d,abs(p.y)*cos(HalfAngle)-p.x*sin(HalfAngle));
else if(ShapeKind>1.5 && ShapeKind<2.5)
{
    float2 q=abs(p)-float2(HalfLength,HalfWidth);
    d=length(max(q,0))+min(max(q.x,q.y),0);
}
else if(ShapeKind>2.5 && ShapeKind<3.5)d=length(float2(max(abs(p.x)-HalfLength,0),p.y))-HalfWidth;
else if(ShapeKind>3.5)d=max(d,InnerRadius-r);
float inside=step(d,0), border=step(-3,-d);
if(count>0)
{
    // Outline the union's exposed perimeter. A minimum rectangle SDF alone has
    // zeroes at internal joins; checking neighboring occupancy removes those
    // seams without rounding the true rectangular ends or filling safe gaps.
    float neighbours=max(max(geometry.UnionDistance(p+float2(3,0),segments,count,HalfWidth,RoundedEnds),
                             geometry.UnionDistance(p-float2(3,0),segments,count,HalfWidth,RoundedEnds)),
                         max(geometry.UnionDistance(p+float2(0,3),segments,count,HalfWidth,RoundedEnds),
                             geometry.UnionDistance(p-float2(0,3),segments,count,HalfWidth,RoundedEnds)));
    border=step(0,neighbours);
}
// Simple shapes use a crisp inward edge, with restrained transparent interiors.
else border=1-step(3.01,-d);
float progress=saturate(Progress), active=step(1.5,Presentation), released=step(.5,Presentation)*(1-active);
float lane=step(.5,count);
float front=lane>0?p.x-lerp(-RibbonLength*.5,RibbonLength*.5,progress):r-lerp(InnerRadius,Radius,progress);
float filled=step(front,0)*step(.00001,progress);
if(progress>=.99999)filled=1;
float3 color=float3(.94,.44,.12);
// Restrained attack tints remain, but direction comes entirely from the shape.
if(DunesStyle<1.5)color=float3(1,.64,.21);
else if(DunesStyle<2.5)color=float3(1,.34,.16);
else if(DunesStyle<3.5)color=float3(.95,.55,.20);
else if(DunesStyle<4.5)color=float3(1,.40,.18);
else if(DunesStyle<5.5)color=float3(.98,.64,.23);
else if(DunesStyle<6.5)color=float3(1,.49,.12);
else if(DunesStyle<7.5)color=float3(1,.72,.27);
else if(DunesStyle<8.5)color=float3(.91,.50,.23);
else color=float3(1,.29,.12);
// Live fill follows the real moving damage band or charging body. The quiet
// captured boundary remains a reference, never a second decorative contour.
if(active>0 && ActiveStyle>.5 && ActiveStyle<1.5)
    filled=step(WaveInner,r)*step(r,WaveOuter);
else if(active>0 && ((ActiveStyle>1.5 && ActiveStyle<2.5) || (DunesStyle>4.5 && DunesStyle<5.5)))
{
    float2 hd=HeadPosition.xy-Origin.xy;
    float2 head=float2(dot(hd,Facing.xy),dot(hd,float2(-Facing.y,Facing.x)));
    filled=step(length(p-head),HalfWidth);
    border*=lerp(.20,1,filled);
}
float impact=saturate(ImpactStrength)*active;
float alpha=lerp(.035,.105,filled)+border*(.57+.21*progress);
if(active>0)
{
    alpha=lerp(.055,.18,filled)+border*.69;
    alpha=max(alpha,impact*.33);
    color=lerp(color,float3(1,.83,.48),impact*.75);
}
// A projectile cast is a launch cue, never a damaging-ground impact flash.
if(released>0)alpha=.02+border*.36;
// Opted-in Causeway fields retain their authored hue and quiet interior, with
// an independent readable border. Dunes callers preserve the exact path above.
if(active>0 && CustomActivePresentation>.5)
{
    float fill=lerp(saturate(ActiveFillOpacity)*.3,saturate(ActiveFillOpacity),filled);
    fill=saturate(fill+saturate(ImpactStrength)*.12);
    alpha=lerp(fill,saturate(ActiveEdgeOpacity),saturate(border));
    color=ActiveColor.rgb;
}
return float4(color,inside*saturate(alpha));
''')
for name, expression in inputs.items():
    assert lib.connect_material_expressions(expression, '', effect, name)
rgb = node(unreal.MaterialExpressionComponentMask)
rgb.set_editor_property('r', True)
rgb.set_editor_property('g', True)
rgb.set_editor_property('b', True)
rgb.set_editor_property('a', False)
alpha = node(unreal.MaterialExpressionComponentMask)
alpha.set_editor_property('r', False)
alpha.set_editor_property('g', False)
alpha.set_editor_property('b', False)
alpha.set_editor_property('a', True)
assert lib.connect_material_expressions(effect, '', rgb, '')
assert lib.connect_material_expressions(effect, '', alpha, '')
assert lib.connect_material_property(rgb, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(mat)
lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
unreal.log(f'DUNES WARNING MATERIAL COMPLETE: {TARGET}')
