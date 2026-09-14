"""Author the original, analytic hostile warning material; no source art needed."""
import unreal

DEST='/Game/Art/Environment'
NAME='M_HostileWarning'
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
mat=unreal.load_asset(f'{DEST}/{NAME}')
if not mat:mat=tools.create_asset(NAME,DEST,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided',True)
mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('disable_depth_test',False)

def node(cls):return lib.create_material_expression(mat,cls)
def scalar(name,value):
    n=node(unreal.MaterialExpressionScalarParameter)
    n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value)
    return n

position=node(unreal.MaterialExpressionWorldPosition)
origin=node(unreal.MaterialExpressionObjectPositionWS)
facing=node(unreal.MaterialExpressionVectorParameter)
facing.set_editor_property('parameter_name','ShapeFacing')
facing.set_editor_property('default_value',unreal.LinearColor(1,0,0,0))
tint=node(unreal.MaterialExpressionVectorParameter)
tint.set_editor_property('parameter_name','Tint')
tint.set_editor_property('default_value',unreal.LinearColor(.95,.25,.08,1))
assert lib.connect_material_property(tint,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
head=node(unreal.MaterialExpressionVectorParameter)
head.set_editor_property('parameter_name','HeadPosition')
head.set_editor_property('default_value',unreal.LinearColor(0,0,0,0))
inputs={'Position':position,'Origin':origin,'Facing':facing,'HeadPosition':head}
for name,value in [('ShapeKind',0),('Width',206),('Height',206),('Radius',100),('InnerRadius',0),('HalfLength',100),('HalfWidth',30),('HalfAngle',.55),('Progress',0),('ActiveStyle',0),('WaveInner',140),('WaveOuter',163),('PixelStep',2)]:
    inputs[name]=scalar(name,value)
opacity=node(unreal.MaterialExpressionCustom)
pins=[]
for name in inputs:
    p=unreal.CustomInput();p.set_editor_property('input_name',name);pins.append(p)
opacity.set_editor_property('inputs',pins)
opacity.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1)
opacity.set_editor_property('code',r'''
float2 delta=Position.xy-Origin.xy;
float2 p=float2(dot(delta,Facing.xy),dot(delta,float2(-Facing.y,Facing.x)));
// Stable two-world-unit clusters give silhouettes deliberate pixel steps.
// This affects rendering only; the native damage boundary stays unchanged.
float pixel=max(1,PixelStep);
p=(floor(p/pixel)+.5)*pixel;
float r=length(p);
float d=r-Radius;
if(ShapeKind>0.5 && ShapeKind<1.5)
    d=max(d,abs(p.y)*cos(HalfAngle)-p.x*sin(HalfAngle));
else if(ShapeKind>1.5 && ShapeKind<2.5) {
    float2 q=abs(p)-float2(HalfLength,HalfWidth);
    d=length(max(q,0))+min(max(q.x,q.y),0);
} else if(ShapeKind>2.5 && ShapeKind<3.5)
    d=length(float2(max(abs(p.x)-HalfLength,0),p.y))-HalfWidth;
else if(ShapeKind>3.5) d=max(d,InnerRadius-r);
float aa=max(.2,pixel*.15);
float footprint=1-smoothstep(-aa,aa,d);
// The entire fixed damage footprint remains faintly readable throughout a cast.
// A brighter region advances spatially using the caster's authoritative clock.
float border=1-smoothstep(3.0-aa,3.0+aa,-d);
float progress=saturate(Progress);
float extent=HalfLength+(ShapeKind>2.5 && ShapeKind<3.5?HalfWidth:0);
float front=r-lerp(ShapeKind>3.5?InnerRadius:0,Radius,progress);
if(ShapeKind>1.5 && ShapeKind<3.5)front=p.x-lerp(-extent,extent,progress);
float filled=(1-smoothstep(-aa,aa,front))*step(.00001,progress);
if(progress>=.99999)filled=1;
// Active hazards share the same visual language, but the bright region follows
// the real contact head or the actual swept damage band, not another timer.
if(ActiveStyle>.5 && ActiveStyle<1.5)
    filled=(1-smoothstep(-aa,aa,WaveInner-r))*(1-smoothstep(-aa,aa,r-WaveOuter));
else if(ActiveStyle>1.5) {
    float2 h=HeadPosition.xy-Origin.xy;
    float2 localHead=float2(dot(h,Facing.xy),dot(h,float2(-Facing.y,Facing.x)));
    filled=1-smoothstep(-aa,aa,length(p-localHead)-HalfWidth);
}
float faint=lerp(.065,.32,border);
float bright=lerp(.30,.86,border);
return footprint*lerp(faint,bright,filled);
''')
for name,n in inputs.items():assert lib.connect_material_expressions(n,'',opacity,name)
assert lib.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
lib.layout_material_expressions(mat);lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
unreal.log('HOSTILE WARNING MATERIAL COMPLETE')
