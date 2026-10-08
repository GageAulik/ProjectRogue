Original main-menu underworld scenery, authored October 8, 2026.

All *-Source.png files are original built-in image_gen outputs and remain
unchanged. Their complete prompts are stored in matching *-Prompt.txt files.
Scene-Source.png establishes the original coherent Greek volcanic composition;
separate depth-plane extraction prompts reconstruct hidden terrain beneath
nearer silhouettes. The user's Death Must Die clip guides composition and
transition motion only. No reference-game artwork is imported.

Runtime plates share a 768x432 native RGBA canvas: Atmosphere (opaque),
FarRuins, MidCliffs, NearTerrain, Foreground and Smoke. LavaGlow and MidLavaGlow
contain only exact hot pixels of their respective production terrain planes.
MainMenu-Manifest.json records sources, hashes, alpha coverage and transforms.

Scripts/prepare_main_menu_art.py reproduces nearest native-grid sampling,
48-color palette simplification with eight reserved molten swatches, binary
terrain-alpha cleanup, coarse smoke opacity levels and upper overscan padding.
MidCliffs has an 80-native-pixel downward canvas translation so the pediment
survives 1.12 cover framing at ultrawide resolutions. This clips only its
hidden bottom base against the fixed canvas; all generated originals remain
archived.

Scripts/import_main_menu_art.py imports eight /Game/Art/MainMenu textures
using nearest filtering, no mipmaps, RGBA vector compression, sRGB, clamp
addressing and never-stream. Art is coarse native data rather than a screen
pixelation filter. Actual game captures are required for final visual review.

Composed-Native-Preview.png shows the production planes together. Cover-*
previews simulate 1.12 aspect-preserving cover at 1600x900,1920x1080 and
3440x1440; they are art-only framing checks, not screenshots of the game.
