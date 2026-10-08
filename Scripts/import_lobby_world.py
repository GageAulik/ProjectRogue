"""Create three original analytic lobby surface materials, without raster edits.

Run in the serialized Unreal Python commandlet. This script never starts an
editor/build itself and only owns the three named /Game/Art/Lobby materials.
Root geometry supplies a 1600-square court overlay at Z=.15, the lower pool,
and small camera-facing particles. Material graphs retain proper world depth.
"""
from pathlib import Path
import hashlib
import json
import math
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
DEST = "/Game/Art/Lobby"
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(DEST)
records = []


def node(mat, cls):
    return lib.create_material_expression(mat, cls)


def scalar(mat, name, default):
    result = node(mat, unreal.MaterialExpressionScalarParameter)
    result.set_editor_property("parameter_name", name)
    result.set_editor_property("default_value", default)
    return result


def vector(mat, name, default):
    result = node(mat, unreal.MaterialExpressionVectorParameter)
    result.set_editor_property("parameter_name", name)
    result.set_editor_property("default_value", unreal.LinearColor(*default))
    return result


def custom(mat, code, inputs):
    result = node(mat, unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    result.set_editor_property("inputs", pins)
    result.set_editor_property("code", code)
    result.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    for name, (expression, output_pin) in inputs.items():
        assert lib.connect_material_expressions(expression, output_pin, result, name)
    return result


def material(name, opaque=False):
    path = DEST + "/" + name
    mat = unreal.load_asset(path) or tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    assert mat, "Could not create " + path
    lib.delete_all_material_expressions(mat)
    properties = {
        "material_domain": unreal.MaterialDomain.MD_SURFACE,
        "shading_model": unreal.MaterialShadingModel.MSM_UNLIT,
        "blend_mode": unreal.BlendMode.BLEND_OPAQUE if opaque else unreal.BlendMode.BLEND_TRANSLUCENT,
        "two_sided": True,
        "disable_depth_test": False,
    }
    for key, value in properties.items():
        mat.set_editor_property(key, value)
    return mat, properties


def finish(mat, properties, rgba, source, parameters, notes):
    color = node(mat, unreal.MaterialExpressionComponentMask)
    for key, value in {"r": True, "g": True, "b": True, "a": False}.items():
        color.set_editor_property(key, value)
    assert lib.connect_material_expressions(rgba, "", color, "")
    assert lib.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if properties["blend_mode"] == unreal.BlendMode.BLEND_TRANSLUCENT:
        alpha = node(mat, unreal.MaterialExpressionComponentMask)
        for key, value in {"r": False, "g": False, "b": False, "a": True}.items():
            alpha.set_editor_property(key, value)
        assert lib.connect_material_expressions(rgba, "", alpha, "")
        assert lib.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat), "Save failed: " + mat.get_path_name()
    reloaded = unreal.load_asset(mat.get_path_name())
    assert reloaded, "Readback failed: " + mat.get_path_name()
    for key, expected in properties.items():
        assert reloaded.get_editor_property(key) == expected, "Graph configuration readback failed: " + key
    package = str(mat.get_path_name()).split(".", 1)[0]
    disk = ROOT / "Content" / (package.removeprefix("/Game/") + ".uasset")
    assert disk.is_file() and disk.stat().st_size > 0, "Saved package missing: " + str(disk)
    records.append({
        "asset": package,
        "saved": True,
        "configuration_readback_verified": True,
        "package_bytes": disk.stat().st_size,
        "package_sha256": hashlib.sha256(disk.read_bytes()).hexdigest(),
        "shader_source_sha256": hashlib.sha256(source.encode("utf-8")).hexdigest(),
        "blend": "opaque" if properties["blend_mode"] == unreal.BlendMode.BLEND_OPAQUE else "translucent",
        "depth_test": True,
        "parameters": parameters,
        "notes": notes,
    })


# Original open-center ritual paving. The meander is an analytic folded path,
# surrounded by independently divided rings; no copied glyphs or raster symbols.
mat, props = material("M_LobbyCourt")
court_parameters = {"Origin": [0, 0, 0, 0], "CellSize": 4.0, "Opacity": 0.82}
court_code = r"""
float cell=max(CellSize,1.0);
float2 p=(floor(Position.xy/cell)+.5)*cell-Origin.xy;
float r=length(p);
float theta=atan2(p.y,p.x)+3.14159265359;
float tau=6.28318530718;
float edge=max(step(abs(r-454.0),2.5),step(abs(r-419.0),2.0));
float inner=step(abs(r-235.0),2.0);
float u=frac(theta*32.0/tau);
float v=(r-345.0)/42.0;
float band=step(0.0,v)*step(v,1.0);
float lower=step(v,.12)*step(.10,u)*step(u,.90);
float left=step(.10,u)*step(u,.20)*step(.10,v)*step(v,.90);
float upper=step(.80,v)*step(v,.90)*step(.10,u)*step(u,.70);
float fold=step(.60,u)*step(u,.70)*step(.34,v)*step(v,.90);
float cross=step(.34,v)*step(v,.44)*step(.36,u)*step(u,.70);
float meander=max(max(lower,left),max(upper,max(fold,cross)))*band;
float spokeAngle=frac(theta*12.0/tau);
float spoke=step(min(spokeAngle,1.0-spokeAngle),.012)*step(235.0,r)*step(r,282.0);
float markerAngle=frac(theta*24.0/tau);
float markers=step(min(markerAngle,1.0-markerAngle),.025)*step(438.0,r)*step(r,447.0);
float pattern=max(edge,max(inner*.65,max(meander*.88,max(spoke*.58,markers*.75))));
float quiet=step(292.0,r)*step(r,297.0)*.18;
float alpha=max(pattern*.82,quiet)*saturate(Opacity);
float3 stone=float3(.085,.155,.185);
float3 bronze=float3(.190,.135,.065);
float3 ink=lerp(stone,bronze,max(meander,markers)*.70+edge*.24);
return float4(ink,alpha);
"""
court_inputs = {
    "Position": (node(mat, unreal.MaterialExpressionWorldPosition), ""),
    "Origin": (vector(mat, "Origin", court_parameters["Origin"]), "RGB"),
    "CellSize": (scalar(mat, "CellSize", 4.0), ""),
    "Opacity": (scalar(mat, "Opacity", .82), ""),
}
finish(mat, props, custom(mat, court_code, court_inputs), court_code, court_parameters,
       {"ground_grid_world_units": 4, "outer_radius_world_units": 460,
        "center_clear_radius_world_units": 232, "suggested_plane": [1600, 1600, .15],
        "artwork": "Original rings, folded Greek meander and twelve segmented spokes; no copied symbols."})


# Low opaque blue-black water. Both the idle currents and entry response use the
# same world cells and a manually supplied clock quantized to eight visual poses/s.
mat, props = material("M_LobbyWater", opaque=True)
diagonal = math.sqrt(.5)
water_origin = [(170.0 + 980.0) * diagonal, (170.0 - 980.0) * diagonal, 0, 0]
water_parameters = {"Origin": water_origin, "CellSize": 4.0, "Clock": 0.0, "WaterActivity": 0.0}
water_code = r"""
float cell=max(CellSize,1.0);
float2 grid=floor(Position.xy/cell);
float2 world=(grid+.5)*cell;
float2 local=world-Origin.xy;
float2 p=float2(dot(local,float2(.70710678118,.70710678118)),dot(local,float2(.70710678118,-.70710678118)));
float t=floor(max(Clock,0.0)*8.0)/8.0;
float grain=frac(sin(dot(grid,float2(12.9898,78.233)))*43758.5453);
float broad=.5+.5*sin(p.y*.036+p.x*.010+t*.43);
float stroke=sin((p.y+t*13.0)*.12+sin(p.x*.041)*.72);
float broken=step(.76,stroke)*step(.32,grain);
float activity=saturate(WaterActivity);
float radius=length(float2(p.x*.65,p.y));
float response=step(.88,sin((radius-t*92.0)*.115))*step(.27,grain)*activity;
float shore=saturate(min(260.0-abs(p.x),160.0-abs(p.y))/36.0);
float3 deep=float3(.011,.020,.029);
float3 body=lerp(deep,float3(.016,.031,.044),floor(broad*4.0)/3.0);
body=lerp(body,float3(.030,.064,.084),broken*.62);
body=lerp(body,float3(.061,.132,.159),response*.65);
body*=lerp(.62,1.0,shore);
return float4(body,1.0);
"""
water_inputs = {
    "Position": (node(mat, unreal.MaterialExpressionWorldPosition), ""),
    "Origin": (vector(mat, "Origin", water_origin), "RGB"),
    "CellSize": (scalar(mat, "CellSize", 4.0), ""),
    "Clock": (scalar(mat, "Clock", 0.0), ""),
    "WaterActivity": (scalar(mat, "WaterActivity", 0.0), ""),
}
finish(mat, props, custom(mat, water_code, water_inputs), water_code, water_parameters,
       {"ground_grid_world_units": 4, "visual_sample_hz": 8,
        "pool_plan_center": [170, 980], "pool_plan_dimensions": [520, 320],
        "runtime": "Set Clock to lobby elapsed seconds; WaterActivity 0..1 strengthens entry/departure ripples.",
        "artwork": "Original analytic currents, coarse noise and stepped radial water response."})


# One lightweight UV silhouette supports both small sparks and a subdued smoke
# cluster. Root supplies position animation and a matching world-size/native grid.
mat, props = material("M_LobbyParticles")
particle_parameters = {"Tint": [1, .48, .12, .72], "NativeGrid": [4, 4, 0, 0],
                       "Clock": 0.0, "Kind": 0.0, "Seed": 0.0}
particle_code = r"""
float2 grid=max(floor(NativeGrid.xy+.5),float2(2,2));
float2 p=(min(floor(saturate(UV)*grid),grid-1.0)+.5)/grid-.5;
float tick=floor(max(Clock,0.0)*8.0);
float phase=frac(sin(tick*.71+Seed*1.37)*913.71);
float mask,gray,alpha;
if(Kind<.5)
{
    // A two-by-two native ember is a deliberate filled pixel cluster. Its
    // sample centers sit at +/- .25, outside the larger-grid diamond mask.
    mask=(grid.x<=2.0&&grid.y<=2.0)?1.0:step(abs(p.x)+abs(p.y),.39);
    float core=step(abs(p.x)+abs(p.y),.17);
    gray=lerp(.60,1.0,core);
    alpha=mask*lerp(.62,.92,step(.46,phase));
}
else
{
    float a=step(length((p-float2(-.10,.04))*float2(1.0,1.15)),.22);
    float b=step(length((p-float2(.12,-.04))*float2(1.05,1.0)),.19);
    float c=step(length((p-float2(.02,-.20))*float2(1.0,1.1)),.15);
    mask=max(a,max(b,c));
    gray=.68+.16*step(.5,p.x+p.y+.5);
    alpha=mask*.25;
}
return float4(Tint*gray,saturate(Opacity)*alpha);
"""
tint = vector(mat, "Tint", particle_parameters["Tint"])
particle_inputs = {
    "UV": (node(mat, unreal.MaterialExpressionTextureCoordinate), ""),
    "Tint": (tint, "RGB"), "Opacity": (tint, "A"),
    "NativeGrid": (vector(mat, "NativeGrid", particle_parameters["NativeGrid"]), "RGB"),
    "Clock": (scalar(mat, "Clock", 0.0), ""),
    "Kind": (scalar(mat, "Kind", 0.0), ""),
    "Seed": (scalar(mat, "Seed", 0.0), ""),
}
finish(mat, props, custom(mat, particle_code, particle_inputs), particle_code, particle_parameters,
       {"visual_sample_hz": 8, "texture_samples": 0,
        "runtime": "Kind0 ember/Kind1 smoke. Set NativeGrid.xy=plane_world_dimensions/4, Tint RGBA, Clock and independent Seed.",
        "artwork": "Original tiny grayscale diamond spark and three-cluster smoke silhouette with transparent background."})

report = {
    "materials": records,
    "saved_materials_verified": len(records) == 3 and all(r["saved"] and r["configuration_readback_verified"] for r in records),
    "raster_sources_changed": False,
    "shared_materials_changed": False,
    "post_process_or_ui_changed": False,
    "acceptance": "Saved packages and graph settings verified; commandlet shader diagnostics and actual game-rendered visual review remain separate requirements.",
}
(ROOT / "Saved" / "LobbyWorldImport.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
unreal.log("LOBBY WORLD MATERIAL IMPORT COMPLETE: three local saved packages verified")
