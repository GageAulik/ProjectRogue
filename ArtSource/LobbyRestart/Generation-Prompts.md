# Lobby restart generation history

The lobby artwork was authored with the built-in ImageGen tool. Generated
originals remain separate from deterministic production samples. The
[exact request journal](Generation-Prompts.json) currently contains forty
captured verbatim requests: fourteen initial/revision requests and twenty-six
subsequent angle, geometry-guide, shelf-edit and calibration requests. This
index describes selection status; it does not reconstruct missing prompt text.
Individual retained `*.prompt.txt` files supply the corresponding corrective
requests. [LobbyRestart-Manifest.json](LobbyRestart-Manifest.json) records the
current source/production hashes, dimensions and anchors.

The user's angle correction supersedes the generic 2:1/26.6° directions in early
requests. Actual straight structural edges are checked against the original
project camera, pitch −50° and yaw −45°: world-aligned ground axes are
±37.45372° and upright world-Z edges are vertical. The
[projection guide](Projection-50Pitch45Yaw-Guide.png) supplies that basis.
Book decoration, vines, flames, cloth, rounded/chipped stone and natural
rock/crystal silhouettes retain their shapes; they are not forced into cuboids.

## Initial requests and preserved history

| Request | Retained generated source | Selection status |
|---|---|---|
| Pillar | `Pillar-FirstSource.png` | Superseded by geometry-guide generation |
| Mirror | `Mirror-FirstSource.png` | Superseded |
| MirrorWide edit | `Mirror-WideRejected-Source.png` | Rejected |
| MirrorIsometric | `Mirror-ObliqueFirst-Source.png` | Superseded by angle correction |
| Shop | `Shop-FirstSource.png` | Superseded by geometry-guide correction |
| Tent | `Tent-FirstSource.png` | Superseded by geometry-guide correction |
| Stash | `Stash-FirstSource.png` | Superseded by geometry-guide generation |
| DrapedWall | `DrapedWall-FirstSource.png` | Superseded by angle correction |
| Grotto | `Grotto-Source.png` | Original natural artwork retained by user |
| Library | `Library-FirstSource.png` | Superseded by guide/calibration sequence |
| Dial | `Dial-Source.png` | Selected; physically projected floor geometry |
| Paving | `Paving-FirstSource.png` | Superseded by quieter paving |
| PavingQuiet | `Paving-Source.png` | Selected |
| Campfire | `Campfire-Source.png` | Original artwork retained by user |

The `MirrorWide` edit used the first mirror as its reference. Both rejected and
superseded mirror sources remain available. The initial floor remains archived
alongside its quieter selected revision. Candidate geometry-guide and angle
inspection sources/overlays are retained under the validation angle-audit
folders; an intermediate generation is not automatically a chosen source.

## Current selected sources

| Asset | Selected request | Current source / production |
|---|---|---|
| Mirror | `Mirror-Angle2` | `Mirror-Source.png` → `Mirror.png` |
| Pillar | `Pillar-ExactGuide` | `Pillar-Source.png` → `Pillar.png` |
| Shop | `Shop-ExactGuide` | `Shop-Source.png` → `Shop.png` |
| Tent | `Tent-ExactGuide` | `Tent-Source.png` → `Tent.png` |
| Stash | `Stash-ExactGuide` | `Stash-Source.png` → `Stash.png` |
| DrapedWall | `DrapedWall-Angle` | `DrapedWall-Source.png` → `DrapedWall.png` |
| Library | `Library-Calibration` | `Library-Source.png` → `Library.png` |
| Grotto | Original `Grotto`; guided alternatives not selected | `Grotto-Source.png` → `Grotto.png` |
| Campfire | Original `Campfire`; guided alternatives not selected | `Campfire-Source.png` → `Campfire.png` |
| Dial | Original `Dial` | `Dial-Source.png` → `Dial.png` |
| Paving | `PavingQuiet` | `Paving-Source.png` → `Paving.png` |

The previous Library single-guide source is preserved as
`Library-GuideFirst-Source.png`. The subsequent shelf-target edit was rejected
and remains `Library-ShelfCorrectionRejected-Source.png`; its measured shelves
became flatter. The final calibration source is also retained as
`Library-CalibrationCandidate-Source.png` and now supplies `Library-Source.png`.
The [calibration scaffold](Guides/Library-GenerationCalibration/Calibration.json)
deliberately requested 40.70° to compensate observed generator flattening. That
input angle is not the game camera or an acceptance target. The final artwork
was checked against the actual ±37.45372° projection in the
[AngleAudit07 record](../../Saved/Validation/LobbyRestart-20261008/AngleAudit07/ReferenceAudit-Measurements.json).

Final Library native shelf fits are −39.3913° and −39.2772°, within the recorded
native ±2° bound; the table rim is −38.8654°. The top source shelf differs from
the target by 2.01033°, exceeding a literal source ±2° check by 0.01033°.
The evidence preserves that discrepancy and the actual sampling transform;
selection does not certify perfect source pixels or every decorative line.
The compact Stash similarly retains a local source-rim discrepancy below one
native pixel of endpoint displacement while its clean seam meets source ±2°.

Native sampling, transparent gutters, atlas assembly, alpha-bound measurement
and anchor generation are deterministic preparation steps rather than image
generation requests. The original Campfire and natural Grotto remain selected
under the user's explicit direction. Straight structural-edge audits do not
apply cube constraints to their organic artwork.

Reference-game texture pixels are excluded from production. Reference camera,
scene coordinates, source silhouette dimensions and pivots remain geometry
measurements in [Reference-Proportions.json](Reference-Proportions.json) and
[Layout-Manifest.json](Layout-Manifest.json). The art uses new decorative forms
and limited liberties within the requested close lobby reference.
