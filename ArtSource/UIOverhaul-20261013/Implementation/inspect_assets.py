"""Verify prepared UI sources without altering PNGs or an existing manifest.

Use --write-manifest only to create a manifest when none exists. Integration
status, runtime review evidence, and other metadata are never rewritten here.
"""
from pathlib import Path
import argparse, hashlib, json
from PIL import Image
ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--write-manifest", action="store_true", help="create a missing manifest; never replace an existing one")
args = parser.parse_args()
manifest_path = ROOT / "Asset-Manifest.json"
if args.write_manifest and manifest_path.exists():
    parser.error("Asset-Manifest.json already exists; use normal check-only invocation. Existing metadata is never overwritten.")
if not args.write_manifest and not manifest_path.exists():
    parser.error("Asset-Manifest.json is missing; use --write-manifest to create it explicitly.")
roles = {
    "PanelFrame": "complete outer silhouette; transparent center; separate quiet backing",
    "MenuBanner": "whole banner; live centered title on opaque crimson inset",
    "ButtonFrame": "whole blank button; live text; integrated focus overlay",
    "TraitDiamond": "whole diamond; upright live icon; neutral frame",
    "EquipmentSlot": "whole neutral shell; actual rarity inner rim drawn separately",
}
result = {"status": "source_preparation_only_not_imported", "reference": "../Review/Campfire-Concept-v8-Subtle-Styx.png",
          "generation": "built-in imagegen; unmodified generated RGBA PNGs",
          "pixel_standards": {
              "icon_effective_grid": [32,32], "icon_padding_per_side": [0.12,0.15],
              "icon_sources": "existing approved equipment/power art retained; no new content icons in this kit",
              "border_uniform_native_grid": None,
              "border_rule": "authored pixel clusters, nearest/no mips, complete silhouette, display-size review",
              "character_world_grid_does_not_apply_to_ui": True,
              "source_alpha_checks": "passed", "runtime_display_scale_review": "pending",
              "ready_for_production_rollout": False},
          "destination": "/Game/Art/UIOverhaul20261013", "assets": []}
for name, usage in roles.items():
    path = ROOT / "Assets" / (name + ".png")
    im = Image.open(path)
    assert im.mode == "RGBA", (name, "RGBA required", im.mode)
    alpha = im.getchannel("A")
    hist = alpha.histogram()
    w,h = im.size
    raw_bbox = alpha.getbbox()
    # Ignore only sub-3.2% alpha when measuring visible bounds; source is untouched.
    bbox = alpha.point(lambda v: 255 if v > 8 else 0).getbbox()
    assert hist[0] > w*h*.05, (name, "missing transparent margin")
    assert hist[255] > 0, (name, "missing solid art")
    center = im.getpixel((w//2,h//2))[3]
    expected = 0 if name in ("PanelFrame","TraitDiamond","EquipmentSlot") else 255
    assert (center == 0 if expected == 0 else center >= 250), (name, "unexpected center alpha", center)
    bounds = list(bbox)
    pad = [bbox[0],bbox[1],w-bbox[2],h-bbox[3]]
    edge_max = max(alpha.crop(b).getextrema()[1] for b in
        [(0,0,w,1),(0,h-1,w,h),(0,0,1,h),(w-1,0,w,h)])
    assert min(pad) > 0 and edge_max <= 1, (name, "visible art reaches canvas edge", pad, edge_max)
    result["assets"].append({
        "id": name, "file": "Assets/"+name+".png", "unreal_name": "T_"+name,
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "dimensions": [w,h], "alpha_bounds_xyxy_exclusive": list(raw_bbox),
        "visible_bounds_xyxy_exclusive": bounds, "visible_alpha_threshold": 8,
        "source_region_xywh": [bbox[0],bbox[1],bbox[2]-bbox[0],bbox[3]-bbox[1]],
        "uv_origin": [bbox[0]/w,bbox[1]/h], "uv_span": [(bbox[2]-bbox[0])/w,(bbox[3]-bbox[1])/h],
        "clear_margin_ltrb": pad, "canvas_edge_max_alpha": edge_max, "center_alpha": center,
        "transparent_pixels": hist[0], "partial_alpha_pixels": sum(hist[1:255]), "opaque_pixels": hist[255],
        "usage": usage, "sampling": {"filter":"nearest","mips":False,"srgb":True,"streaming":False,"address":"clamp"},
        "review": "RGBA/visible-padding checks passed; faint alpha<=1 may remain at edges; PNG unmodified; in-game appearance/layout unvalidated"
    })
if args.write_manifest:
    # Exclusive creation also protects a manifest created after the first check.
    try:
        with manifest_path.open("x", encoding="utf-8") as output:
            output.write(json.dumps(result,indent=2)+"\n")
    except FileExistsError:
        parser.error("Asset-Manifest.json was created during inspection; it has not been replaced.")
    print("Created Asset-Manifest.json; no existing manifest was replaced.")
else:
    existing = json.loads(manifest_path.read_text(encoding="utf-8"))
    records = existing.get("assets", [])
    by_id = {asset.get("id"): asset for asset in records}
    differences = []
    if len(records) != len(roles) or set(by_id) != set(roles):
        differences.append("assets: expected exactly the five known source IDs, without duplicates")
    # Compare only reproducible source/import-contract fields. Descriptive
    # usage, review text, and all integration/status metadata remain untouched.
    measured_fields = (
        "file", "unreal_name", "sha256", "dimensions", "alpha_bounds_xyxy_exclusive",
        "visible_bounds_xyxy_exclusive", "visible_alpha_threshold", "source_region_xywh",
        "uv_origin", "uv_span", "clear_margin_ltrb", "canvas_edge_max_alpha", "center_alpha",
        "transparent_pixels", "partial_alpha_pixels", "opaque_pixels", "sampling",
    )
    for measured in result["assets"]:
        recorded = by_id.get(measured["id"], {})
        for field in measured_fields:
            if recorded.get(field) != measured[field]:
                differences.append(f"{measured['id']}.{field}: recorded={recorded.get(field)!r}; measured={measured[field]!r}")
    if differences:
        parser.error("Source checks differ from the manifest; no files changed:\n" + "\n".join(differences))
    print("All five sources match Asset-Manifest.json; manifest and integration metadata unchanged.")
print(json.dumps([{"id":a["id"],"size":a["dimensions"],"bounds":a["visible_bounds_xyxy_exclusive"],"margins":a["clear_margin_ltrb"],"partial_alpha":a["partial_alpha_pixels"]} for a in result["assets"]],indent=2))

