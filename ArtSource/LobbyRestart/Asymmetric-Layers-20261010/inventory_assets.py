"""Inspect immutable source PNGs; writes metadata only, never image pixels."""
from pathlib import Path
import hashlib
import json
from PIL import Image

ROOT = Path(__file__).parent
inventory = []
for path in sorted(ROOT.glob("*.png")):
    with Image.open(path) as im:
        entry = dict(name=path.name, canvas=list(im.size), mode=im.mode,
                     sha256=hashlib.sha256(path.read_bytes()).hexdigest())
        if "A" in im.getbands():
            alpha = im.getchannel("A")
            entry.update(bbox=list(alpha.getbbox()),
                         solid_bbox=list(alpha.point(lambda p: 255 if p >= 128 else 0).getbbox() or alpha.getbbox()),
                         alpha_extrema=list(alpha.getextrema()),
                         transparent_fraction=round(alpha.histogram()[0] / (im.width * im.height), 4))
        inventory.append(entry)
(ROOT / "Asset-Inventory.json").write_text(json.dumps(inventory, indent=2) + "\n")
print(f"Inspected {len(inventory)} unchanged PNGs.")
