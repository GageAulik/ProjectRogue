"""Embed the original PNGs in an editable, self-contained SVG composition.

Run with Python 3 from any directory. Layout.json and every PNG are read only.
This uses the standard library only and performs no raster-image processing.
"""
from pathlib import Path
import base64
import hashlib
import json
import math
import re
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent
SVG_NS = "http://www.w3.org/2000/svg"
XLINK_NS = "http://www.w3.org/1999/xlink"
INKSCAPE_NS = "http://www.inkscape.org/namespaces/inkscape"
ET.register_namespace("", SVG_NS)
ET.register_namespace("xlink", XLINK_NS)
ET.register_namespace("inkscape", INKSCAPE_NS)


def tag(name):
    return f"{{{SVG_NS}}}{name}"


def fmt(value):
    value = float(value)
    if not math.isfinite(value):
        raise ValueError("Layout coordinates must be finite numbers.")
    return f"{value:.12g}"


def numbers(values):
    return " ".join(fmt(value) for value in values)


def read_png(filename, expected_hash=None):
    path = (ROOT / filename).resolve()
    path.relative_to(ROOT)
    raw = path.read_bytes()
    if raw[:8] != b"\x89PNG\r\n\x1a\n" or raw[12:16] != b"IHDR":
        raise ValueError(f"Not a PNG with an IHDR header: {filename}")
    width = int.from_bytes(raw[16:20], "big")
    height = int.from_bytes(raw[20:24], "big")
    sha256 = hashlib.sha256(raw).hexdigest()
    if expected_hash and sha256 != expected_hash:
        raise ValueError(f"{filename} differs from its Layout.json hash. Update the asset layout before rebuilding this composition.")
    if width <= 0 or height <= 0:
        raise ValueError(f"Invalid PNG dimensions: {filename}")
    return dict(raw=raw, width=width, height=height, sha256=sha256,
                uri="data:image/png;base64," + base64.b64encode(raw).decode("ascii"))


def svg_id(value, used):
    base = "layer-" + re.sub(r"[^A-Za-z0-9_.-]", "-", str(value))
    result = base
    suffix = 2
    while result in used:
        result = f"{base}-{suffix}"
        suffix += 1
    used.add(result)
    return result


def make_layer(root, definitions, source, order, png, used, background=False, stage_size=None):
    name = source.get("name", source.get("id", "Artwork"))
    layer_id = svg_id(source.get("id", name), used)
    attributes = {
        "id": layer_id,
        f"{{{INKSCAPE_NS}}}groupmode": "layer",
        f"{{{INKSCAPE_NS}}}label": str(name),
        "data-source-file": source["file"],
        "data-source-sha256": png["sha256"],
        "data-depth": fmt(order),
        "data-kind": "background" if background else source.get("_kind", "prop"),
    }
    if source.get("visible", True) is False:
        attributes["style"] = "display:none"
    group = ET.SubElement(root, tag("g"), attributes)
    ET.SubElement(group, tag("title")).text = str(name)
    ET.SubElement(group, tag("desc")).text = (
        f"Original {source['file']} PNG bytes embedded unchanged. "
        f"Source dimensions {png['width']} by {png['height']}; SHA256 {png['sha256']}."
    )
    if background:
        ET.SubElement(group, tag("image"), {
            "id": layer_id + "-image", "x": "0", "y": "0",
            "width": fmt(stage_size[0]), "height": fmt(stage_size[1]),
            "preserveAspectRatio": "none", "image-rendering": "pixelated",
            f"{{{XLINK_NS}}}href": png["uri"],
        })
        return

    crop = source.get("bbox", source.get("crop", [0, 0, png["width"], png["height"]]))
    if len(crop) != 4:
        raise ValueError(f"{name}: crop must be [x, y, width, height].")
    x, y, width, height = map(float, crop)
    if x < 0 or y < 0 or width <= 0 or height <= 0 or x + width > png["width"] + 1 or y + height > png["height"] + 1:
        raise ValueError(f"{name}: crop extends outside the original PNG.")
    size = list(map(float, source["size"]))
    foot = list(map(float, source["foot"]))
    pivot = list(map(float, source.get("pivot", [.5, 1.])))
    if min(size) <= 0:
        raise ValueError(f"{name}: native size must be positive.")
    left, top = foot[0] - pivot[0] * size[0], foot[1] - pivot[1] * size[1]
    group.set("data-native-size", numbers(size))
    group.set("data-foot", numbers(foot))
    group.set("data-pivot", numbers(pivot))
    group.set("data-source-crop", numbers(crop))
    group.set("data-flip-x", "true" if source.get("flip_x") else "false")
    clip_id = layer_id + "-source-clip"
    clip = ET.SubElement(definitions, tag("clipPath"), {"id": clip_id, "clipPathUnits": "userSpaceOnUse"})
    ET.SubElement(clip, tag("rect"), {"x": fmt(x), "y": fmt(y), "width": fmt(width), "height": fmt(height)})
    flip = bool(source.get("flip_x", False))
    placed_x = left + size[0] if flip else left
    scale_x = -size[0] / width if flip else size[0] / width
    transform = f"translate({numbers([placed_x, top])}) scale({numbers([scale_x, size[1] / height])}) translate({numbers([-x, -y])})"
    placement = ET.SubElement(group, tag("g"), {"transform": transform})
    ET.SubElement(placement, tag("image"), {
        "id": layer_id + "-image", "x": "0", "y": "0",
        "width": str(png["width"]), "height": str(png["height"]),
        "preserveAspectRatio": "none", "image-rendering": "pixelated",
        "clip-path": f"url(#{clip_id})", f"{{{XLINK_NS}}}href": png["uri"],
    })


def main():
    layout_path = ROOT / "Layout.json"
    layout_bytes = layout_path.read_bytes()
    layout = json.loads(layout_bytes.decode("utf-8-sig"))
    stage_size = list(map(float, layout["canvas"]))
    root = ET.Element(tag("svg"), {
        "version": "1.1", "width": fmt(stage_size[0] * 2), "height": fmt(stage_size[1] * 2),
        "viewBox": numbers([0, 0, *stage_size]), "image-rendering": "pixelated",
        "style": "overflow:hidden;image-rendering:pixelated", "role": "img",
        "aria-labelledby": "composition-title composition-description",
    })
    ET.SubElement(root, tag("title"), {"id": "composition-title"}).text = layout.get("title", "Layered lobby art study")
    ET.SubElement(root, tag("desc"), {"id": "composition-description"}).text = (
        "Art-only composition of original PNG images in separate named layers, with the actual player-scale reference. "
        "Placement follows Layout.json. No raster artwork is changed and no game content is imported."
    )
    definitions = ET.SubElement(root, tag("defs"))
    used = set()
    entries = [(0, -1, {"id": "Background", "name": "Background — unchanged", "file": layout["background"],
                       "source_sha256": layout.get("background_sha256"), "_kind": "background"})]
    for index, source in enumerate(layout.get("layers", [])):
        source = {**source, "_kind": "prop"}
        depth = source.get("zIndex", 1000 + math.floor(float(source["foot"][1]) * 10 + .5))
        entries.append((float(depth), index, source))
    character = layout.get("character")
    if character and character.get("file"):
        depth = character.get("zIndex", 1000 + math.floor(float(character["foot"][1]) * 10 + .5))
        entries.append((float(depth), len(entries), {**character, "_kind": "character"}))
    assets = []
    for depth, _, source in sorted(entries, key=lambda row: (row[0], row[1])):
        png = read_png(source["file"], source.get("source_sha256"))
        make_layer(root, definitions, source, depth, png, used,
                   background=source["_kind"] == "background", stage_size=stage_size)
        assets.append(dict(file=source["file"], sha256=png["sha256"], kind=source["_kind"], depth=depth))
    ET.SubElement(root, tag("metadata")).text = json.dumps({
        "layout_sha256": hashlib.sha256(layout_bytes).hexdigest(),
        "native_canvas": layout["canvas"], "output_scale": 2,
        "source_png_bytes_unchanged": True, "game_imported": False,
        "raster_sampling": "Original source pixels embedded; image-rendering pixelated. SVG viewer sampling may differ from the HTML preview's explicit native-grid canvas sampling.",
        "assets_in_draw_order": assets,
    }, indent=2)
    ET.indent(root, space="  ")
    output = ROOT / "Layered-Lobby.svg"
    ET.ElementTree(root).write(output, encoding="utf-8", xml_declaration=True)

    # Verify the saved artifact remains self-contained and embeds each original
    # byte stream, rather than relying on an external file or raster conversion.
    parsed = ET.parse(output).getroot()
    images = parsed.findall(f".//{tag('image')}")
    if len(images) != len(assets):
        raise AssertionError("SVG image count differs from the composition.")
    for image, asset in zip(images, assets):
        uri = image.attrib[f"{{{XLINK_NS}}}href"]
        if not uri.startswith("data:image/png;base64,"):
            raise AssertionError("SVG contains an external image dependency.")
        if hashlib.sha256(base64.b64decode(uri.partition(",")[2])).hexdigest() != asset["sha256"]:
            raise AssertionError(f"Embedded bytes changed for {asset['file']}.")

    prop_count = len(layout.get("layers", []))
    character_note = "No character is defined in this layout."
    if character:
        size = character["size"]
        world = character.get("world_size", [value * layout.get("world_units_per_logical_pixel", 3) for value in size])
        character_note = (
            f"The existing player atlas frame is displayed at {fmt(size[0])} x {fmt(size[1])} native pixels "
            f"({fmt(world[0])} x {fmt(world[1])} world units at the current scale). "
            "The original atlas is embedded unchanged; an SVG clip selects its frame."
        )
    readme = f"""ASYMMETRIC LOBBY — LAYERED ART STUDY

Layered-Lobby.svg is a self-contained composition with {prop_count} separate generated prop PNG layers, an unchanged background layer, and a separate player-scale reference. Every PNG is embedded byte-for-byte. Named layers are available in SVG editors that support Inkscape layers; no raster artwork is flattened, repainted, rotated or rewritten.

The native stage is {fmt(stage_size[0])} x {fmt(stage_size[1])}; the SVG opens at {fmt(stage_size[0] * 2)} x {fmt(stage_size[1] * 2)}. Crop rectangles, sizes, foot anchors, pivots, horizontal facing (flip_x), visibility and drawing order come from Layout.json. Facing uses a reversible scene transform; source pixels remain unchanged. Explicit zIndex takes precedence; otherwise drawing order follows the same foot-Y rule as the preview.

{character_note}

Open index.html for the interactive preview. Toggle individual props or the character, choose Fit / 1x / 2x, select a prop and use arrow keys to move 1 native pixel or Shift + arrow to move 8 pixels. Foot coordinates can also be entered directly. Reset restores the initial placements; Export layout downloads the current JSON without changing source files.

The HTML preview explicitly samples props to its native pixel grid. The SVG preserves full source PNGs and requests pixelated rendering; exact sampling can vary by SVG viewer.

This is an art composition study only. No game code, imported assets, collision, animation or gameplay behavior is changed. The flame is a static pose. Painted perspective is a visual study, not a certification of mathematically exact camera alignment.

To rebuild the SVG after the artwork and Layout.json are updated:
    python build_layered_svg.py

The generator uses only the Python standard library, validates recorded PNG hashes and crop bounds, and verifies all embedded PNG bytes after writing. It writes only Layered-Lobby.svg and this README.txt.
"""
    (ROOT / "README.txt").write_text(readme, encoding="utf-8")
    print(json.dumps(dict(svg=str(output), native_canvas=layout["canvas"], prop_layers=prop_count,
                          embedded_png_layers=len(assets), original_png_bytes_verified=True,
                          bytes=output.stat().st_size), indent=2))


if __name__ == "__main__":
    main()
