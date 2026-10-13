"""Staged importer for new UI overhaul assets. Not run by preparation."""
from pathlib import Path
import hashlib
import json
import struct
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
kit = root / "ArtSource/UIOverhaul-20261013/Implementation"
manifest = json.loads((kit / "Asset-Manifest.json").read_text(encoding="utf-8"))
destination = "/Game/Art/UIOverhaul20261013"
allowed = {"PanelFrame", "MenuBanner", "ButtonFrame", "TraitDiamond", "EquipmentSlot"}
assert manifest["destination"] == destination
assert {a["id"] for a in manifest["assets"]} == allowed
assert len(manifest["assets"]) == len(allowed)
prepared = []
for asset in manifest["assets"]:
    name = asset["id"]
    source = (kit / asset["file"]).resolve()
    assert source == (kit / "Assets" / (name+".png")).resolve()
    data = source.read_bytes()
    assert hashlib.sha256(data).hexdigest() == asset["sha256"], name+" source changed"
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    assert list(struct.unpack(">II", data[16:24])) == asset["dimensions"]
    assert data[25] == 6, name+" requires RGBA"
    path = destination + "/T_" + name
    # Refuse all overwrites before any import. A partial failed run must be
    # inspected before retrying; never erase a pre-existing package.
    assert not unreal.EditorAssetLibrary.does_asset_exist(path), path+" already exists"
    prepared.append((source,path,asset))
unreal.EditorAssetLibrary.make_directory(destination)
report = {"status": "import_in_progress", "assets": []}
report_path = root / "Saved/Validation/UIOverhaul-20261013/AssetImport.json"
report_path.parent.mkdir(parents=True,exist_ok=True)
report_path.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
for source,path,asset in prepared:
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = "T_" + asset["id"]
    task.automated = True
    task.save = False
    task.replace_existing = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(path)
    assert isinstance(texture,unreal.Texture2D), path
    settings = {
        "filter": unreal.TextureFilter.TF_NEAREST,
        "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        "compression_settings": unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        "srgb": True, "never_stream": True,
        "address_x": unreal.TextureAddress.TA_CLAMP,
        "address_y": unreal.TextureAddress.TA_CLAMP,
    }
    for key,value in settings.items():
        texture.set_editor_property(key,value)
        assert texture.get_editor_property(key) == value, (path,key)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture), path
    report["assets"].append({"asset":path,"source":str(source),"sha256":asset["sha256"],
                            "properties":{k:str(v) for k,v in settings.items()}})
    report_path.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
report["status"] = "imported_not_runtime_integrated"
report_path.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
unreal.log("ROGUE_UI_OVERHAUL_SOURCE_ASSETS_IMPORTED")

