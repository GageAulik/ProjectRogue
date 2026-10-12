"""Export the existing scene to JPG, retaining the preview's native pixel sampling."""
from pathlib import Path
from PIL import Image
import argparse
import json

ROOT = Path(__file__).parent
parser = argparse.ArgumentParser()
parser.add_argument("--layout", default="Layout.json")
parser.add_argument("--output", default="Player-Hub-Preview-v2.jpg")
args = parser.parse_args()
layout = json.loads((ROOT / args.layout).read_text())
scale = 2
size = tuple(value * scale for value in layout["canvas"])
with Image.open(ROOT / layout["background"]) as source:
    composition = source.convert("RGBA").resize(size, Image.Resampling.NEAREST)
layers = list(layout["layers"]) + [layout["character"]]
layers.sort(key=lambda layer: layer.get("zIndex", 1000 + round(layer["foot"][1] * 10)))
for layer in layers:
    if not layer.get("visible", True):
        continue
    x, y, width, height = layer.get("bbox", layer.get("crop"))
    with Image.open(ROOT / layer["file"]) as source:
        sprite = source.convert("RGBA").crop((x, y, x + width, y + height))
        native = tuple(max(1, round(value)) for value in layer["size"])
        sprite = sprite.resize(native, Image.Resampling.NEAREST)
        if layer.get("flip_x", False):
            sprite = sprite.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        sprite = sprite.resize(tuple(round(value * scale) for value in layer["size"]), Image.Resampling.NEAREST)
    position = tuple(round((layer["foot"][i] - layer["pivot"][i] * layer["size"][i]) * scale) for i in range(2))
    composition.alpha_composite(sprite, position)
output = ROOT / args.output
composition.convert("RGB").save(output, "JPEG", quality=98, subsampling=0)
with Image.open(output) as checked:
    assert checked.format == "JPEG" and checked.size == size
print(json.dumps({"file": str(output), "format": "JPEG", "size": size, "layers": len(layers)}))
