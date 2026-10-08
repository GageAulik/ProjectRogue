"""Import original measured lobby art and its independent lit receiver material.

Run once from a serialized Unreal editor commandlet after prepare_lobby_art.py.
No existing environment, expedition, character or menu assets are overwritten.
"""
from pathlib import Path
import hashlib
import json
import struct
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT / "ArtSource/Lobby"
DEST = "/Game/Art/Lobby"
manifest = json.loads((ART / "Lobby-Manifest.json").read_text(encoding="utf-8"))
assert manifest["world_units_per_native_pixel"] == 4.0
for name, expected in manifest["original_hashes"].items():
    assert hashlib.sha256((ART / name).read_bytes()).hexdigest() == expected, "Generated original changed: " + name
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.EditorAssetLibrary.make_directory(DEST)
records = []


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


texture_entries = []
for entry in manifest["textures"]:
    assert digest(ART / entry["source"]) == entry["source_sha256"], "Original changed: " + entry["name"]
    texture_entries.append(entry)
    if "emission" in entry:
        texture_entries.append(entry["emission"])
tasks = []
for entry in texture_entries:
    source = ART / entry["production_source"]
    assert digest(source) == entry["production_sha256"], "Native derivative changed: " + source.name
    header = source.read_bytes()[:33]
    assert list(struct.unpack(">II", header[16:24])) == entry["native_dimensions"]
    assert header[25] == 6, "Native PNG must preserve RGBA."
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = DEST
    task.destination_name = entry["asset"].rsplit("/", 1)[1]
    task.automated = task.save = task.replace_existing = True
    tasks.append(task)
tools.import_asset_tasks(tasks)
textures = {}
for entry in texture_entries:
    texture = unreal.load_asset(entry["asset"])
    assert texture, entry["asset"]
    ground = entry.get("opaque_surface", False)
    settings = {
        "filter": unreal.TextureFilter.TF_NEAREST,
        "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        "compression_settings": unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        "srgb": True, "never_stream": True,
        "address_x": unreal.TextureAddress.TA_MIRROR if ground else unreal.TextureAddress.TA_CLAMP,
        "address_y": unreal.TextureAddress.TA_MIRROR if ground else unreal.TextureAddress.TA_CLAMP,
    }
    for key, value in settings.items():
        texture.set_editor_property(key, value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert texture.get_editor_property("filter") == unreal.TextureFilter.TF_NEAREST
    assert texture.get_editor_property("mip_gen_settings") == unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS
    textures[entry["asset"]] = texture
    records.append({"asset": entry["asset"], "native_dimensions": entry["native_dimensions"], "source_sha256": entry["production_sha256"]})


def node(mat, cls):
    return lib.create_material_expression(mat, cls)


def connect(a, out, b, pin):
    assert lib.connect_material_expressions(a, out, b, pin)


def scalar(mat, name, value):
    result = node(mat, unreal.MaterialExpressionScalarParameter)
    result.set_editor_property("parameter_name", name)
    result.set_editor_property("default_value", value)
    return result


def vector(mat, name, value):
    result = node(mat, unreal.MaterialExpressionVectorParameter)
    result.set_editor_property("parameter_name", name)
    result.set_editor_property("default_value", unreal.LinearColor(*value))
    return result


def custom(mat, code, inputs, output):
    result = node(mat, unreal.MaterialExpressionCustom)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    result.set_editor_property("inputs", pins)
    result.set_editor_property("code", code)
    result.set_editor_property("output_type", output)
    for name, (expression, output_pin) in inputs.items():
        connect(expression, output_pin, result, name)
    return result


collection = unreal.load_asset("/Game/Art/Lighting/MPC_RogueLighting")
assert collection, "Existing live scenery lighting collection must be retained."


def collection_parameter(mat, name):
    result = node(mat, unreal.MaterialExpressionCollectionParameter)
    result.set_editor_property("collection", collection)
    result.set_editor_property("parameter_name", name)
    return result


def make_sprite(name, emission=False):
    path = DEST + "/" + name
    mat = unreal.load_asset(path) or tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("disable_depth_test", False)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
    mapped = custom(mat,
        "return UV*float2(UScale,VScale)+float2(UOffset,VOffset);",
        {"UV": (uv, ""), "UScale": (scalar(mat, "UScale", 1), ""), "VScale": (scalar(mat, "VScale", 1), ""),
         "UOffset": (scalar(mat, "UOffset", 0), ""), "VOffset": (scalar(mat, "VOffset", 0), "")},
        unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    sample = node(mat, unreal.MaterialExpressionTextureSampleParameter2D)
    sample.set_editor_property("parameter_name", "AtlasTexture")
    sample.set_editor_property("texture", textures["/Game/Art/Lobby/T_Lobby_AchievementMirror"])
    connect(mapped, "", sample, "UVs")
    tint = vector(mat, "Tint", (1, 1, 1, 1))
    color = node(mat, unreal.MaterialExpressionMultiply)
    connect(sample, "RGB", color, "A")
    connect(tint, "RGB", color, "B")
    final = color
    if not emission:
        position = node(mat, unreal.MaterialExpressionWorldPosition)
        inputs = {"Base": (color, ""), "Position": (position, ""),
                  "Enabled": (collection_parameter(mat, "LightingEnabled"), ""),
                  "Receive": (scalar(mat, "LightingReceive", 1), "")}
        # Same bounded receiver and live36 light identities as current scenery.
        # Native textures supply the grid directly; no arbitrary64px crop cap.
        code = "[branch] if(Enabled*Receive<.001) return Base; float2 at=(floor(Position.xy/4)+.5)*4; float3 illumination=0;\n"
        for index in range(36):
            inputs[f"P{index}"] = (collection_parameter(mat, f"LightPosition{index}"), "")
            inputs[f"C{index}"] = (collection_parameter(mat, f"LightColor{index}"), "")
            code += f"[branch] if(C{index}.a>.001){{float2 d=at-P{index}.xy; [branch] if(all(abs(d)<P{index}.ww)){{float t=saturate(1-length(d)/max(1,P{index}.w)); illumination+=C{index}.rgb*C{index}.a*t*t*(3-2*t);}}}}\n"
        code += "illumination=min(illumination,float3(.9,.9,.9)); float3 lit=Base*(float3(.86,.91,.98)+illumination*.78)+illumination*.105; return lerp(Base,lit,saturate(Enabled*Receive));"
        final = custom(mat, code, inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        final.set_editor_property("desc", "StyxLobbyLightingOutput")
    opacity = node(mat, unreal.MaterialExpressionMultiply)
    connect(sample, "A", opacity, "A")
    connect(tint, "A", opacity, "B")
    assert lib.connect_material_property(final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert lib.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
    records.append({"material": path, "lighting_receiver": not emission})


make_sprite("M_LobbySprite")
make_sprite("M_LobbyEmission", emission=True)

# Independent clone retains the current ground receiver and its36 live source
# identities. Change only the original ground sampler's texture and UV policy.
stone_path = DEST + "/M_LobbyStone"
stone_material = unreal.load_asset(stone_path) or unreal.EditorAssetLibrary.duplicate_asset(
    "/Game/Art/Environment/M_EnvironmentGround", stone_path)
assert stone_material
stone_output = lib.get_material_property_input_node(stone_material, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert stone_output and stone_output.get_editor_property("desc") == "StyxLightingOutput"
visited = set()
stone_samples = []
stone_tints = []
stone_normals = []


def visit(expression):
    if not expression or expression.get_path_name() in visited:
        return
    visited.add(expression.get_path_name())
    if isinstance(expression, unreal.MaterialExpressionTextureSampleParameter2D):
        if str(expression.get_editor_property("parameter_name")) == "GroundTexture":
            stone_samples.append(expression)
    if isinstance(expression, unreal.MaterialExpressionVectorParameter):
        if str(expression.get_editor_property("parameter_name")) == "Tint":
            stone_tints.append(expression)
    if isinstance(expression, unreal.MaterialExpressionPixelNormalWS):
        stone_normals.append(expression)
    for predecessor in lib.get_inputs_for_material_expression(stone_material, expression):
        visit(predecessor)


visit(stone_output)
assert len(stone_samples) == 1, "Expected one independent ground sampler."
stone_sample = stone_samples[0]
stone_sample.set_editor_property("texture", textures["/Game/Art/Lobby/T_Lobby_Stone"])
stone_uv_inputs = lib.get_inputs_for_material_expression(stone_material, stone_sample)
stone_mapping = next((expression for expression in stone_uv_inputs if isinstance(expression, unreal.MaterialExpressionCustom)), None)
assert stone_mapping, "Existing world-UV mapper missing."
stone_mapping.set_editor_property("code", "return (floor(Position.xy/4)+.5)/64;")
# The first runtime review exposed overly busy, bright repeating paving. Reduce
# material contrast before the unchanged live lighting receiver while preserving
# the authored mesh tint and making side/riser faces darker than upward faces.
# Source pixels, native sampling and global expedition parents are preserved.
style_tint = stone_tints[0] if stone_tints else vector(stone_material, "Tint", (1, 1, 1, 1))
surface_normal = stone_normals[0] if stone_normals else node(stone_material, unreal.MaterialExpressionPixelNormalWS)
quiet_inputs = list(stone_output.get_editor_property("inputs"))
quiet_names = {str(pin.get_editor_property("input_name")) for pin in quiet_inputs}
for name in ("StyleTint", "SurfaceNormal"):
    if name not in quiet_names:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        quiet_inputs.append(pin)
stone_output.set_editor_property("inputs", quiet_inputs)
connect(style_tint, "RGB", stone_output, "StyleTint")
connect(surface_normal, "", stone_output, "SurfaceNormal")
old_quiet_stone = "Base=lerp(float3(.026,.037,.052),Base*.70,.34);"
quiet_stone = "Base=lerp(StyleTint*float3(.026,.037,.052),Base*.70,.34)*lerp(.55,1.0,saturate(abs(SurfaceNormal.z)));"
lighting_lines = [line for line in stone_output.get_editor_property("code").splitlines()
                  if line.strip() not in (old_quiet_stone, quiet_stone)]
stone_output.set_editor_property("code", quiet_stone + "\n" + "\n".join(lighting_lines))
lib.layout_material_expressions(stone_material)
lib.recompile_material(stone_material)
assert unreal.EditorAssetLibrary.save_loaded_asset(stone_material)
records.append({"material": stone_path, "lighting_receiver": True, "native_tile": [64, 64], "world_tile": [256, 256], "world_units_per_native_pixel": 4,
                "color_policy": "Before live lighting: lerp(StyleTint*linearRGB(.026,.037,.052),Base*.70,.34)*lerp(.55,1,abs(PixelNormalWS.z)); preserves native sampling and authored tint; side/riser faces are darker."})
for entry in manifest["textures"]:
    assert digest(ART / entry["source"]) == entry["source_sha256"]
for name, expected in manifest["original_hashes"].items():
    assert digest(ART / name) == expected
(ROOT / "Saved/LobbyArtImport.json").write_text(json.dumps({
    "status": "Imported; runtime visual review required.",
    "assets": records, "sources_unchanged": True,
    "native_manifest": str(ART / "Lobby-Manifest.json"),
    "world_units_per_native_pixel": 4.0,
    "settings": "RGBA, nearest, no mipmaps, no stream, clamp sprites, mirror stone.",
}, indent=2) + "\n", encoding="utf-8")
unreal.log("LOBBY ART IMPORT COMPLETE: 8 original modular props, stone, approved world bonfire derivative, exact authored emission planes, current 36-source lighting receiver.")
