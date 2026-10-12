# Complete dimensional lobby assets

The current replacement is built from exact world-XYZ construction guides for
all six props. Forty-seven registered rigid cores provide the approved depth,
steps, shelves, tops and sides. Original64px materials and coarse modeled Greek
contents supply the surfaces; no front-elevation poster defines their volume.

`RogueDimensionalNativeBake.h` renders those completed objects directly at the
six declared native canvases using the unchanged camera and guide pivots. The
inspected Run02 captures have binary alpha and clean transparent margins.
`NativeRendered/Native-Render-Manifest.json` preserves their unchanged hashes;
`Scripts/import_native_dimensional_bakes.py` imports only the six new
`T_DimensionalNative*` textures. Complete2.5D native visuals retain the physical
scaffolds and walking bounds. Actual runtime ordering and traversal must be
verified separately; selected edge measurements do not certify every face or
user visual acceptance.

Selected native presentation uses `M_DimensionalNativeSprite`: raw captured
color, nearest alpha and a small local character reveal. It keeps the rest of
the object opaque at service approaches. The historical `M_DimensionalSprite`
and original texture assets remain preserved.

The following generated-sprite preparation workflow is historical. Its Monument
trial was rejected after actual game review and is not the current visual.

This independent pass retains full three-quarter sprite designs rather than
putting a flat front elevation onto a box. Original generated PNGs and exact
generation prompts/records are retained. The unchanged approved concept remains
the composition/style reference; the original camera and fire remain required.
The presence of this pipeline does not imply generated-source or visual approval.

`Scripts/prepare_dimensional_lobby_assets.py` prepares import pixels only. It
does not generate, repaint, colour-quantize, remove backgrounds or change alpha
values. It crops optional nonzero-alpha bounds, applies a **single isotropic
nearest transform**, and adds transparent padding to a fixed native canvas.
An actual source ground-center pivot is required; alpha bottom and construction
guide points are never silently treated as the generated asset's pivot.

`Preparation-Inputs.json` holds six provisional canvases:

| Asset | Native canvas | Texture under `/Game/Art/LobbyRestart/DimensionalPass` |
|---|---|---|
| Monument | 160×200 | `T_DimensionalMonument` |
| Library | 112×128 | `T_DimensionalLibrary` |
| Equipment | 144×128 | `T_DimensionalEquipment` |
| Merchant | 160×144 | `T_DimensionalMerchant` |
| Chest | 80×64 | `T_DimensionalChest` |
| Portal | 96×160 | `T_DimensionalPortal` |

Set each source path and exact `generation_record` path, then supply
`ground_pivot_source_pixels` or `ground_pivot_source_uv` plus its actual
measurement provenance. Relative paths resolve within this folder. Optional
`depth_guides` preserve actual source endpoints and their measurement method.
Run the preparer with `--only Monument` for the first asset. Missing sources
remain pending. An importable `Dimensional-Art-Manifest.json` is created from
prepared entries and retains other prepared assets when only one is updated.
Previous native files are retained in Saved evidence by hash.

The manifest records every source/production/record hash, native canvas, crop
and uniform mapping, alpha bounds at1/128/254, actual ground pivot, physical
billboard size at2.34375world units per native pixel and observed pixel cluster
counts. Those observations do not prove a generated source used an exact native
lattice. Source/native structural traces and real-game review remain separate.

`Scripts/import_dimensional_lobby_assets.py` runs only when explicitly launched
by the main implementation. `-DimensionalImportOnly=Monument` restricts the first
import. It creates independent nearest/clamped, no-mipmap RGBA textures and
`M_DimensionalSprite`, with white Tint and EmissiveScale1. It does not modify old
materials. AtlasTexture and U/VOffset/U/VScale match URogueArtSpriteComponent.
Tint.a and optional Opacity control stable screen-cell Bayer coverage for masked
foreground reveal; surviving fragments remain opaque and depth-writing.
No cold wash, global exposure gain, or perspective UV warp is inherited.
Local floor/contact lighting remains a separate runtime concern.

`Guides/Monument-Projection160x200.png` is an opaque white/grayscale mathematical
input scaffold, never imported art. Its JSON provides world XYZ corners, exact
-50°/-45° projection, ground axes±37.45372°, explicit native ground center80,140,
and honest corner-rounding uncertainty. It does not certify generated output.
Review enlargements, source/native preparation records and protected-fire checks
live under `Saved/Validation/ApprovedConcept-20261009/DimensionalPass`.
