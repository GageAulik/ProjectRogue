ASYMMETRIC LOBBY — LAYERED ART STUDY

Layered-Lobby.svg is a self-contained composition with 11 separate generated prop PNG layers, an unchanged background layer, and a separate player-scale reference. Every PNG is embedded byte-for-byte. Named layers are available in SVG editors that support Inkscape layers; no raster artwork is flattened, repainted, rotated or rewritten.

The native stage is 896 x 504; the SVG opens at 1792 x 1008. Crop rectangles, sizes, foot anchors, pivots, horizontal facing (flip_x), visibility and drawing order come from Layout.json. Facing uses a reversible scene transform; source pixels remain unchanged. Explicit zIndex takes precedence; otherwise drawing order follows the same foot-Y rule as the preview.

The existing player atlas frame is displayed at 22.46 x 30.08 native pixels (67.38 x 90.24 world units at the current scale). The original atlas is embedded unchanged; an SVG clip selects its frame.

Open index.html for the interactive preview. Toggle individual props or the character, choose Fit / 1x / 2x, select a prop and use arrow keys to move 1 native pixel or Shift + arrow to move 8 pixels. Foot coordinates can also be entered directly. Reset restores the initial placements; Export layout downloads the current JSON without changing source files.

The HTML preview explicitly samples props to its native pixel grid. The SVG preserves full source PNGs and requests pixelated rendering; exact sampling can vary by SVG viewer.

This is an art composition study only. No game code, imported assets, collision, animation or gameplay behavior is changed. The flame is a static pose. Painted perspective is a visual study, not a certification of mathematically exact camera alignment.

To rebuild the SVG after the artwork and Layout.json are updated:
    python build_layered_svg.py

The generator uses only the Python standard library, validates recorded PNG hashes and crop bounds, and verifies all embedded PNG bytes after writing. It writes only Layered-Lobby.svg and this README.txt.
