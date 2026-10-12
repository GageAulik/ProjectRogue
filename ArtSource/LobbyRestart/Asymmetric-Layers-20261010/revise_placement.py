"""Revise independent scene transforms; never modify source artwork."""
from pathlib import Path
import json

ROOT = Path(__file__).parent
layout = json.loads((ROOT / "Layout-v1.json").read_text())
# id: (native height, native foot x/y). Width retains each asset's aspect ratio.
placements = {
    "Portal": (128, [168, 231]),
    "Quest": (106, [262, 170]),
    "Canopy": (144, [337, 261]),
    "Library": (80, [548, 182]),
    "Rack": (102, [630, 243]),
    "Forge": (114, [731, 324]),
    "Chest": (38, [701, 366]),
    "Lantern": (75, [212, 288]),
    "Hearth": (42, [410, 437]),
    "Flame": (37, [410, 422]),
}
for layer in layout["layers"]:
    height, foot = placements[layer["id"]]
    _, _, width_source, height_source = layer["bbox"]
    layer["size"] = [round(height * width_source / height_source), height]
    layer["foot"] = foot
    layer["world_size"] = [value * layout["world_units_per_logical_pixel"] for value in layer["size"]]
    layer["editor_placement"] = "Independent selectable actor with editable transform; source image remains separate."
layout["character"]["foot"] = [659, 341]
layout["revision"] = "v2: larger usable surfaces; perimeter station groups; unchanged player dimensions."
layout["editor_assembly_requirements"] = [
    "Each prop remains a separately selectable, movable actor in the editor.",
    "Background is a separate locked reference plane, never a baked merger of these props.",
    "Expose location and scale; preserve a consistent foot pivot and camera-facing art orientation.",
    "Campfire hearth and flame stay separate with optional shared parent for moving together.",
    "Respect saved actor transforms; do not reset manual placement from a hardcoded layout during construction or play.",
    "Implementation is deferred; these are art composition transforms and future editor requirements."
]
payload = json.dumps(layout, indent=2) + "\n"
(ROOT / "Layout-v2.json").write_text(payload)
(ROOT / "Layout.json").write_text(payload)
(ROOT / "manifest.js").write_text("window.LOBBY_ART = " + json.dumps(layout, indent=2) + ";\n")
print("Updated ten separate transforms; player dimensions and all source PNGs unchanged.")
