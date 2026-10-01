"""Unreal commandlet: import unchanged Causeway PNGs after complete measurement.

No source pixels or shared materials are altered. A Causeway-only clone retains
the existing Dunes lighting/sampling and adds proven disjoint-fragment masks.
"""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
source = root / "ArtSource/MourningCauseway"
document = json.loads((source / "Measurements.json").read_text(encoding="utf-8"))
assert not document["missing"], "Measure the complete roster and props before importing"
assert len(document["sheets"]) == 21
assert unreal.load_asset("/Game/Art/AshenDunes/Animation/M_DunesAnimation"), "Required existing coarse animation material is missing"
tools = unreal.AssetToolsHelpers.get_asset_tools()
material_path = "/Game/Art/MourningCauseway/Animation/M_CausewayAnimation"
report = {"sourcePixelsUnchanged": True, "material": material_path, "textures": []}
textures = {}
for sheet in document["sheets"]:
    path = source / sheet["directory"] / sheet["file"]
    assert hashlib.sha256(path.read_bytes()).hexdigest() == sheet["sha256"], path
    assert all(f["foreignAlphaPixelsAfterClip"] == 0 for f in sheet["frames"])
    assert all(f["ownAlphaPixelsClipped"] == 0 for f in sheet["frames"])
    folder = "/Game/Art/MourningCauseway/" + sheet["directory"]
    asset = "T_" + sheet["name"]
    unreal.EditorAssetLibrary.make_directory(folder)
    task = unreal.AssetImportTask()
    task.filename = str(path)
    task.destination_path = folder
    task.destination_name = asset
    task.automated = task.save = task.replace_existing = True
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(folder + "/" + asset)
    assert texture, sheet["name"]
    for key, value in {"filter": unreal.TextureFilter.TF_NEAREST,
                       "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                       "compression_settings": unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
                       "srgb": True, "never_stream": True,
                       "address_x": unreal.TextureAddress.TA_CLAMP,
                       "address_y": unreal.TextureAddress.TA_CLAMP}.items():
        texture.set_editor_property(key, value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    textures[sheet["name"]] = texture
    assert hashlib.sha256(path.read_bytes()).hexdigest() == sheet["sha256"], "Source changed during import"
    report["textures"].append({"name": sheet["name"], "asset": folder + "/" + asset,
                               "source": str(path.relative_to(root)), "sha256": sheet["sha256"],
                               "frames": len(sheet["frames"]), "effectiveBudget": sheet["budget"]})

lib = unreal.MaterialEditingLibrary


def node(material, kind):
    return lib.create_material_expression(material, kind)


def scalar(material, name, value):
    result = node(material, unreal.MaterialExpressionScalarParameter)
    result.set_editor_property("parameter_name", name)
    result.set_editor_property("default_value", value)
    return result


def vector(material, name, value):
    result = node(material, unreal.MaterialExpressionVectorParameter)
    result.set_editor_property("parameter_name", name)
    result.set_editor_property("default_value", unreal.LinearColor(*value))
    return result


def custom(material, code, inputs, output=unreal.CustomMaterialOutputType.CMOT_FLOAT1):
    result = node(material, unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    result.set_editor_property("inputs", pins)
    result.set_editor_property("code", code)
    result.set_editor_property("output_type", output)
    for name, (expression, output_pin) in inputs.items():
        assert lib.connect_material_expressions(expression, output_pin, result, name)
    return result


def save(material):
    lib.layout_material_expressions(material)
    lib.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)


# Clone once, then append one alpha-only gate. Re-import is idempotent and never
# mutates the shared Dunes parent or excludes any alpha belonging to this pose.
material = unreal.load_asset(material_path)
if not material:
    material = unreal.EditorAssetLibrary.duplicate_asset("/Game/Art/AshenDunes/Animation/M_DunesAnimation", material_path)
assert material
existing_alpha = lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY)
assert existing_alpha
if existing_alpha.get_editor_property("desc") != "CausewayDisjointFrameMask":
    uv = node(material, unreal.MaterialExpressionTextureCoordinate)
    inputs = {"A": (existing_alpha, ""), "UV": (uv, "")}
    for parameter, default in (("GridX", 48), ("GridY", 48), ("UOffset", 0), ("VOffset", 0), ("UScale", 1), ("VScale", 1)):
        inputs[parameter] = (scalar(material, parameter, default), "")
    for index in range(4):
        cut = vector(material, f"FrameCut{index}", (0, 0, 0, 0))
        inputs[f"C{index}"] = (cut, "RGB")
        inputs[f"H{index}"] = (cut, "A")
    code = "float2 g=max(float2(GridX,GridY),1);float2 q=(min(floor(saturate(UV)*g),g-1)+.5)/g;float2 p=float2(UOffset,VOffset)+q*float2(UScale,VScale);bool cut=false;"
    for index in range(4):
        code += f"cut=cut||(p.x>=C{index}.x&&p.x<C{index}.z&&p.y>=C{index}.y&&p.y<H{index});"
    code += "return A*(!cut&&all(p>=0)&&all(p<=1)?1:0);"
    masked = custom(material, code, inputs)
    masked.set_editor_property("desc", "CausewayDisjointFrameMask")
    assert lib.connect_material_property(masked, "", unreal.MaterialProperty.MP_OPACITY)
save(material)

# The marker samples exactly the same 64-pixel canvas as the pickup, with a
# one-cell yellow silhouette edge. The source never appears as fine-detail UI.
sheet = next(s for s in document["sheets"] if s["name"] == "Chalice")
frame = sheet["frames"][0]
sw, sh = sheet["width"], sheet["height"]
x, y, width, height = frame["rect"]
bounds = frame["alphaBounds"]
aspect = width / height
gx, gy = max(1, round(64 * min(1, aspect))), max(1, round(64 / max(1, aspect)))
marker_path = "/Game/Art/MourningCauseway/Props/M_ChaliceMarker64"
marker = unreal.load_asset(marker_path) or tools.create_asset("M_ChaliceMarker64", "/Game/Art/MourningCauseway/Props", unreal.Material, unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(marker)
for key, value in {"shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT, "two_sided": True, "disable_depth_test": False}.items():
    marker.set_editor_property(key, value)
uv = node(marker, unreal.MaterialExpressionTextureCoordinate)
local = custom(marker, "return (UV-.5)*1.15+.5;", {"UV": (uv, "")}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
samples = {}
center = None
for yy in range(-1, 2):
    for xx in range(-1, 2):
        mapped = custom(marker, f"float2 q=(floor(UV*float2({gx},{gy}))+.5+float2({xx},{yy}))/float2({gx},{gy});return float2({x/sw:.12f},{y/sh:.12f})+q*float2({width/sw:.12f},{height/sh:.12f});", {"UV": (local, "")}, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        texture = node(marker, unreal.MaterialExpressionTextureSampleParameter2D)
        texture.set_editor_property("parameter_name", "AtlasTexture")
        texture.set_editor_property("texture", textures["Chalice"])
        assert lib.connect_material_expressions(mapped, "", texture, "UVs")
        alpha = custom(marker, f"return step(.55,A)*(UV.x>={bounds[0]/sw:.12f}&&UV.x<{bounds[2]/sw:.12f}&&UV.y>={bounds[1]/sh:.12f}&&UV.y<{bounds[3]/sh:.12f}?1:0);", {"A": (texture, "A"), "UV": (mapped, "")})
        samples[f"A{len(samples)}"] = (alpha, "")
        if xx == 0 and yy == 0:
            center = texture
edge = custom(marker, "return max(max(max(A0,A1),max(A2,A3)),max(max(A5,A6),max(A7,A8)))*(1-A4);", samples)
out_alpha = custom(marker, "return saturate(A+E)*Opacity;", {"A": samples["A4"], "E": (edge, ""), "Opacity": (scalar(marker, "Opacity", 1), "")})
rgb = custom(marker, "float3 c=lerp(float3(1,.84,.06),C,A);return min(c*12.92,pow(max(c,0.00313067),1/2.4)*1.055-.055);", {"C": (center, "RGB"), "A": samples["A4"]}, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
assert lib.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(out_alpha, "", unreal.MaterialProperty.MP_OPACITY)
save(marker)
report["chaliceMarkerMaterial"] = marker_path
report["visualAcceptance"] = "Pending actual game captures; successful import is not visual acceptance."
(root / "Saved/CausewayArtImport.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
unreal.log("CAUSEWAY ART IMPORT COMPLETE: immutable sources, measured frames, isolated coarse materials")
