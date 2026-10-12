# Lobby restart art sources

This folder contains the new October 8, 2026 lobby art experiment. The user
requested a fresh level with Death Must Die's lobby framing, layout and closely
matching environmental art, with limited creative liberties. This is the
explicit lobby-only exception recorded in [ArtDirection](../../Docs/ArtDirection.md).
Character and expedition revamps remain deferred. Preparation and import do not
establish visual acceptance.

## Provenance

The new artwork was authored with the built-in ImageGen tool. Generated originals
remain in the `*-Source.png` files; production sampling never replaces those
originals. `Mirror-FirstSource.png` preserves the first narrow mirror generation;
`Mirror-WideRejected-Source.png` preserves the subsequently rejected wide edit.
The chosen second angle-corrected mirror is now `Mirror-Source.png` and supplies
`Mirror.png`; `Mirror-ObliqueFirst-Source.png` preserves its earlier angled version.
Initial sources for replaced architectural props remain as `*-FirstSource.png`.
The chosen calibrated Library source is `Library-Source.png`; its previous
single-guide source remains `Library-GuideFirst-Source.png`, and the rejected
shelf edit remains `Library-ShelfCorrectionRejected-Source.png`.
The quieter floor revision is `Paving-Source.png`; the first paving
generation remains `Paving-FirstSource.png`.
The prompt history is indexed in [Generation-Prompts.md](Generation-Prompts.md);
the exact tool-request log is [Generation-Prompts.json](Generation-Prompts.json).

Reference evidence consists of the supplied October 8 17:29:52 recording, the
running reference game, and read-only installed Unity scene/asset metadata.
Production contains newly generated artwork and independently authored
materials/geometry. No reference-game texture pixels are imported. Temporary
reference inspection previews belong outside this production folder.

## Production inventory

The [art manifest](LobbyRestart-Manifest.json) is authoritative for hashes, native
dimensions, opaque bounds, measured anchors, and imported texture paths. The
current set contains eleven textures:

| Asset | Production canvas | Purpose |
|---|---:|---|
| Pillar | 112 × 320 | Modular stone columns |
| Mirror | 224 × 317 | Angled achievement mirror |
| Shop | 155 × 160 | Merchant/Forge station scenery |
| Tent | 144 × 178 | Cloth shelter |
| Stash | 55 × 64 | Compact equipment chest |
| DrapedWall | 256 × 256 | Cavern wall and foreground silhouette |
| Grotto | 125 × 184 | Talent recess |
| Library | 124 × 144 | Books and supporting post arrangement |
| Dial | 512 × 512 | Central painted stone dial |
| Paving | 128 × 128 | Repeating stone floor tile |
| Campfire | 192 × 96 atlas | Eight 48 × 48 animation frames |

The two manifests separate physical layout from art sampling:

- [Layout-Manifest.json](Layout-Manifest.json): camera, reference origin, floor
  outline, service positions, approach points and central dial proportions.
- [Reference-Proportions.json](Reference-Proportions.json): exact source
  rectangles/pivots/transforms, active versus inactive variants, transformed
  silhouette bounds, and composite reference arrangements. It contains geometry
  and scalar measurements, not imported artwork. Production comparisons are
  snapshots and can become stale after a later art resampling.
- [Reference-PillarBodyAnchors.json](Reference-PillarBodyAnchors.json): active
  pillar-body silhouette bases and per-variant dimensions, restored from the
  serialized mesh origin. Decoded tight sprite canvases have trimmed origins;
  their original-canvas pivots cannot be applied directly to those cropped
  images. Ground-layer centers and body-bottom anchors are separate.

## Scale and import

Reference sprites use 48 pixels per Unity unit. The measured orthographic camera
has a full vertical span of 7.5 units, corresponding to a 640 × 360 source-pixel
view at 16:9. A 1920 × 1080 comparison view displays that scale at 3×. These are
derived art/camera relationships; they do not claim the reference game's internal
render resolution.

The ProjectRogue lobby uses 112.5 projected world units per reference Unity unit:
`112.5 / 48 = 2.34375` world units per native art pixel. Modular sprites retain
their original canvas ratio during nearest-neighbor sampling and receive a
transparent gutter. The production manifest records alpha-128 bounds and the
measured opaque-base anchor in normalized coordinates from the image's top-left.
The generated C++ art table consumes those same dimensions and anchors.

Texture import uses nearest filtering, no mipmaps, retained alpha, and clamp
addressing for props. Paving uses wrap addressing. The square painted dial now
lies on a physical circular floor plane. Its apparent ellipse follows the
preserved project camera; this follows the user's later angle correction and
supersedes the earlier reference-ellipse compensation. That floor transform is
distinct from sprite aspect-preserving sampling.
Scenery, contact shadows, localized light, eight-frame fire, particles and
spectral beacons remain independent runtime elements.

The sampling source is [prepare_lobby_restart_art.py](../../Scripts/prepare_lobby_restart_art.py)
and the import source is [import_lobby_restart_art.py](../../Scripts/import_lobby_restart_art.py).
The generated `RogueLobbyRestartArt.h` must be refreshed from the manifest whenever
production canvases or anchors change. For current implementation and review
status, see [LobbyRestart.md](../../Docs/LobbyRestart.md).

## Review status

The user's later steering requires actual straight structural edges to share the
original project projection: camera pitch −50°, yaw −45°, upright world-Z edges
vertical, and world-aligned ground edges at ±37.45372° in the image. The ground
angle is `atan(sin(50°))`; generic 2:1 or 26.6° sprite instructions are superseded.
The authored [projection guide](Projection-50Pitch45Yaw-Guide.png) supplies this
basis to the corrective generations.

The original pre-angle-correction Campfire artwork remains selected because the
user explicitly retained it. The original natural Grotto artwork also remains
selected. Their generated guided alternatives are not chosen production sources.
Flames, organic rock/crystal outlines, cropped or rounded stone, cloth and curved
forms must retain their natural shapes; the structural-edge audit does not turn
those forms into cuboids or constrain every carved line to a camera axis.

[Initial trace measurements](../../Saved/Validation/LobbyRestart-20261008/AngleAudit01/Angle-Measurements.json)
and their [contact sheet](../../Saved/Validation/LobbyRestart-20261008/AngleAudit01/01-Angle-Audit-Contact-Sheet.png)
record seven measurable props with at least one incompatible ground axis. The
natural Grotto has no reliable straight orthogonal base pair and is unmeasurable,
not passed. Manual source endpoints are mapped through the sampling transform;
they are not computer-vision detections. The allowance is the larger of 2° or
`atan(1 native pixel / traced segment length)`. Conditional inverse-projection
checks document the orthogonal-box assumption independently of object yaw.

Corrective stages retain their rejected candidates and separate source/native
measurements. Current selections are supported by the
[Mirror step-rim audit](../../Saved/Validation/LobbyRestart-20261008/AngleAudit03/ReferenceAudit-Measurements.json),
[Pillar repeated-ledge audit](../../Saved/Validation/LobbyRestart-20261008/AngleAudit04/ReferenceAudit-Measurements.json),
[Stash source/native audit](../../Saved/Validation/LobbyRestart-20261008/AngleAudit05/ReferenceAudit-Measurements.json),
and [final Library audit](../../Saved/Validation/LobbyRestart-20261008/AngleAudit07/ReferenceAudit-Measurements.json).
The companion camera/layout agent's station records are retained under the same
angle-audit folders. Pixel fits explicitly distinguish manually selected
corridors, thresholds, selected columns and residuals from manual endpoint
traces. Mapped native coordinates are not independent automatic native edge
detections.

The final Library's two sampled long shelf rims are −39.3913° and −39.2772°,
with deviations of 1.9375° and 1.8234° from the actual camera axis; its tabletop
rim is −38.8654°, a 1.4117° deviation. These meet the stated native ±2° bound.
The top shelf's source fit differs by 2.01033°, just 0.01033° beyond a literal
source ±2° check. That discrepancy is retained; selection uses the stated native
raster criterion and does not assert a mathematically perfect source. The
generation-only 40.70° calibration scaffold compensates generator flattening;
the output was checked against the actual 37.45372° game axis.

The compact Stash retains a local source-rim discrepancy within less than one
native pixel of endpoint displacement. Its clean structural seam passes the
source ±2° check. Short cap faces have larger one-pixel quantization limits;
their selected-edge result does not certify every carved or curved surface.

Current art and layout are a close reference study with newly authored
decorative forms and measured proportions, with the deliberately narrower,
diagonally facing mirror following the user's steering. Earlier proportion
comparison snapshots precede the latest sampling and must not be treated as
current-canvas measurements. The manifest above records the final selected
samples. Record the final revision's stationary views, walking routes, occlusion
and interactions in the implementation document before claiming runtime visual
acceptance or a pixel-perfect reproduction.
