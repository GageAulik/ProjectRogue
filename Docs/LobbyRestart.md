# Approved asymmetric lobby — October 12, 2026

The current lobby is the approved AsymmetricV6 assembly in
`/Game/Maps/LobbyRestart`. It uses the approved pixel repaint of the selected
Map-03-Asymmetric background at
`ArtSource/LobbyRestart/Background-Pixel-20261012/Background-Remade.png`, and
the placements in `ArtSource/LobbyRestart/Asymmetric-Layers-20261010/Layout-v6.json`.
This replaces the earlier OriginalStyle, arcade and dimensional experiments
recorded below. `Docs/ArtDirection.md` is the current visual authority.

The background and separate transparent props share an 896x504 logical
composition at three world units per logical pixel. The background now uses
the same explicit logical-grid sampling as the props, with nearest filtering
and no mipmaps. `Scripts/import_lobby_pixel_background.py` updates only the
background texture/material and leaves the saved map untouched; the full lobby
importer also retains the approved repaint. The original PNG remains archived.
The retained
-50/-45 orthographic camera uses width 1500 during gameplay; the saved overview
camera uses width 2688. The room has a level floor without stairs or raised
platforms. The Golden Light retains its original animated shaft and ground ring;
the Achievement Mirror draws behind the shaft. The lobby flame is a static pose,
and the Forge remains one compound workshop image.

Twelve saved `ARogueLobbyProp` actors include the background, independent props,
Golden Light and an editor-only player scale reference. The reference is hidden
in gameplay. Hearth and Flame remain separate attached actors. Saved actor
transforms are authoritative: construction and lobby transitions preserve
manual placements, while interaction points and contacts follow actor transforms.
The importer preserves existing placements on subsequent runs.

`Open-Lobby-Editor.bat` opens the saved scene and pilots its overview camera.
If a previous background build left a suffixed module, the launcher restores a
normal module build only after all project editor/game processes are closed.
It refuses to close an existing session. The nine services retain stable IDs;
Descent Keystone departure requires an explicit interaction and Enter to confirm.

Completed scene evidence is in `Saved/Validation/AsymmetricV6-20261011`:
`Tests02` records four passes with no warnings; saved-map checks verify all
twelve approved placements and preservation of a moved mirror and hearth/flame
attachment after reopening. `Views1920Final` records all nine service views and
the full-room overview at 1920x1080. The subsequent
`Saved/Validation/MirrorLight-20261011/Canonical` review passed with the canonical
module and corrected mirror/light layering. Protected player files remained
unchanged. These rendered checks were views-only; they do not establish rendered
departure coverage or human gameplay acceptance of every possible arrangement.
Fresh release checks and package provenance are recorded separately.

The approved October 12 background repaint is imported into the existing
`T_Background` / `MI_Background` assets with explicit 896x504 pixel sampling.
`Saved/Validation/BackgroundPixel-20261012/Import.json` records that all 75
other protected assets and all source images remained unchanged. Its `Views01`
review passed at 1920x1080 with zero failures and sixteen protected player files
unchanged; the full-room overview and nine service views were visually checked.
Both prior background packages are backed up in that evidence directory.

## Historical Original Styx style — October 10, 2026

This superseded revision restored the original game's visual family throughout the
existing `/Game/Maps/LobbyRestart` room. The October 8 opening menu, original
sanctuary and Shores of Styx gameplay are the style authority. Earlier concept
directions below are historical and must not be combined into the current brief.

`ArtSource/LobbyRestart/OriginalStyle-20261010/Implementation-Prompt.txt` records
the replacement brief. The original production paving replaces the lavender
floor at its established 128-pixel/384-world-unit scale. Seven station props are
redrawn in warm limestone, bronze, olive ivy and coarse connected clusters;
the monument uses Greek relief instead of demon panels. Physical walls,
pillars, steps and foundations share broad stone shade planes. The cavern is
subdued behind the room, and the difficulty service reuses the original brazier.

Camera, layout, routes, service identities, original campfire and heroes remain
unchanged. Fresh source measurements and per-sprite calibration live beside
the artwork; fitted camera axes do not certify every hand-painted edge.
New engine captures and checks belong under
`Saved/Validation/OriginalStyle-20261010`. Technical verification is separate
from the user's visual acceptance.

## Historical compact arcade sanctuary — October 9, 2026

The current authorized revision follows the user's latest sanctuary reference:
`ArtSource/LobbyRestart/ArcadeSanctuary-20261009/Reference.png`. Its compact
layout, teal canopy, green portal, square Greek mosaic, amber monument and
original campfire supersede the mirrored red concept and older passes below.
The map remains `/Game/Maps/LobbyRestart` in the editor.

The seven new props share a three-world-unit logical pixel grid. Their original
image files remain unchanged. Measured straight-edge families drive per-asset
projection calibration for the existing -50/-45 orthographic camera; organic
cloth, flames and foliage keep their natural shapes. The calibration records
local drawing residuals separately from exact fitted directions. Floor and
enclosing masonry are separate world geometry; furniture uses shared physical
footprints and preserves the nine existing service identities.

Source implementation and import are complete. Current engine screenshots,
movement checks and build evidence belong under
`Saved/Validation/ArcadeSanctuary-20261009`. These remain separate from earlier
results and from the user's visual acceptance. The following sections preserve
the history of superseded implementations.

# Canopy cohesion pass — October 9, 2026

The user rejected the retained painted teal canopy as inconsistent with the
six coarse guide-derived props. They also rejected the first168x192 grayscale
replacement guide: its legacy support positions made a tilted banner and an
undersized table. That diagnostic is superseded. The revised shape must read as
a proper covered stall, with a broad roof, visible front/back depth and overhang,
coherent aligned supports and a substantial table underneath. Its final native
canvas/pivot come from the corrected geometry at2.34375world units per pixel and
the unchanged-50/-45 camera. Canopy-specific support placement and collision may
be revised together; Dealer's identity and ground foot remain stable and its
approach and surrounding routes must stay usable. Sagging cloth, its flap and ivy
retain natural shapes and are excluded from rigid box checks. Dark Greek stone,
muted teal, aged timber and restrained bronze replace pale highlights and tiny
foliage detail. The original six native images/textures, fire, heroes and other
services remain preserved.

This is the authorized current pass. Actual native rendering/import, seven-family
activation, visible angle traces, walking review and new packaged build are
verified separately under `Saved/Validation/CanopyMatch-20261009`. Earlier six-
family results below remain historical evidence for that version, rather than
proof that the new canopy is already complete or visually accepted.

Guide03 is the implemented construction: sixteen rigid cores, coherent rear
timber supports, external stone caps, natural cloth roof/curtain and a substantial
counter. Its direct native168x192 render from CanopyNativeBake01 was inspected
and imported as T_DimensionalNativeCanopy without resizing. All seven native
families activate together; the prior six images and texture assets remain
unchanged. The collision follows the four new support bases and190x96 table
centered at local(0,-80), excluding Dealer's obsolete circular station blocker.
The logical service foot, approach, original camera, fire and stable IDs remain
preserved. Final gameplay/screenshots/package results are separate Saved evidence
for this exact revision, rather than implied by the earlier six-family checks.

# Fixed-guide dimensional replacement — October 9, 2026

The current lobby source replaces the six rejected thin environmental assets
with complete world-XYZ objects based on the measured construction guides. The
Library keeps the user's approved cabinet depth, shelves and proportions, with
separate books, bindings, scrolls and Greek vessels. The Monument has its guide's
connected steps, thick columns, lintel, deep bronze recess and raised trident/
laurel relief. Equipment, Merchant, Chest and Portal have their own complete
guide-derived frames, counters, sides, hardware and contents. The generated
Monument source05 and Library painting are retained historical trials; the
user rejected the former's actual game appearance despite selected edge passes.
Neither whole-object bitmap is the production replacement.

The six completed objects are rendered directly to their declared native pixel
canvases using the exact guide camera, density and ground pivots. Run02 captures
were inspected and selected as complete2.5D presentation, preserving visible
tops, sides, recesses and contents with literal larger pixels. The unchanged PNGs
and their import contract are in `NativeRendered/Native-Render-Manifest.json`.
Normal full art presents the six native objects as one set when resources are
ready, retaining registered guide bodies and shared walking bounds. Diagnostic
bake/blockout modes use the real scaffolds. Runtime ordering, texture dimensions
and visible pixel traces are separate from hidden scaffold projection evidence.
The native material keeps the object opaque except for a small character-centered
reveal where it overlaps the hero. It bypasses the generic whole-object fade that
hid the first integrated Monument and Library at their service approaches.

The original red flag now hangs beside the bottom entrance on an actual supported
cloth surface. Pillars and walls have clipped/bevelled profiles, fluted ribs,
carved Greek bands and varied coarse stone courses within the shared collision
envelopes. Original native64px stone, timber and cloth surfaces use nearest
sampling with a150-world-unit repeat, preserving2.34375world units per texel.
An independent raw unlit material supplies explicit face shading, dark sRGB
contents and masked foreground reveal without the previous color multiplier.
This does not claim that every mesh silhouette is snapped to a native bitmap grid
or that Death Must Die's internal PPI has been reproduced.

All six real ground bases now use shared full rounded-rectangle walking bounds.
Four service approaches and several route breadcrumbs were adjusted to fit a
radius24 hero without changing service feet or IDs. Initial analytical route
sampling found zero failures and a minimum25.6756world-unit clearance. Actual
keyboard motion then exposed corner cutting near the furniture. The shared
routes now add explicit Equipment, Chest, Portal and fire-loop bends; a
continuous controller/resolver model reaches all107 targets at five movement
step settings. Actual movement and departure/return evidence must be read
separately from that analytical model.

The original camera, square Greek inlay, teal canopy, fire artwork/eight-frame
animation, current heroes, nine service identities, saves and expedition remain
the preserved systems. Implementation metadata is in
`ArtSource/LobbyRestart/DimensionalPass/Fixed-Guide-Geometry-Record.json`; exact
instructions and later user corrections are in `Approved-Replacement-Prompt.txt`.
Current render, all47 rigid guide-bound comparisons, independent visible-pixel
traces, native tests and actual keyboard traversal belong under
`Saved/Validation/DimensionalPass-20261009`. The final delivery receipt is written
there only after those checks and the new playable build complete. Passing
geometry or functional checks does not imply user visual acceptance.

The following section records the preceding playable reconstruction, including
its superseded flat panels and old evidence. It is retained as history.

# Approved concept reconstruction — October 9, 2026

The selected `exec-aff26c82` scene supersedes the earlier Death Must Die layout
described in the historical October8 notes below. The authoritative untouched
reference is `ArtSource/ArtDirection/LobbyRestart-Approved-Concept-20261009.png`;
the approved executable specification is
`ArtSource/LobbyRestart/ApprovedConcept-Rebuild-Prompt.txt`.

The lobby has been reconstructed in the freshly blank-authored
`/Game/Maps/LobbyRestart`. A concave triangulated floor, world-axis masonry,
fluted pillars, broken wall fragments, foundations, monument stairs, external
steps and a flush square Greek meander/trident/laurel inlay replace the rejected
layout. Original native stone/paving/inlay graphics are reproducible with
`Scripts/approved_concept_native_geometry.py`. The mosaic mask samples the exact
same world-plane paving beneath the ornament, avoiding a separate dark carpet.
Flat original achievement, equipment and book artwork occupies actual upright
world-axis planes; shelf and table edges are physical geometry. The teal canopy,
spectral station and chest retain their measured original lobby art.
The compact merchant has an actual world-axis timber frame/counter, a pitched
cloth canopy with uneven sagged edges, and flat front-elevation pixel ornament
on real upright planes. Its earlier isometric painted candidates are archived
but not imported: the counter correction passed selected native rails, while
the wooden ridge remained1.52native pixels outside the strict target. The final
rigid frame therefore supplies its perspective through real geometry.
Canopy support footprints remain in navigation; their duplicate opaque shafts
are omitted from full art because the checked composite already paints them.

The original camera remains pitch−50°, yaw−45°, orthographic width1500,16:9.
The separate documentation overview fits actual mesh vertices and transformed
local sprite corners, retains the same angle, and records its larger width;
it restores the original gameplay view afterward. It is not a new game camera.
Actual complex engine traces hit the constructed floor atZ−0.6. The live
projection audit records selected genuine mesh-boundary endpoints, world-axis
classification, screen points, UVs and projection errors. Painted organic rock,
cloth, fire and decorative curves are outside that structural-angle claim.

Billboard assets retain2.34375world units per native pixel, including the640×360
organic cavern backdrop. Its view-up placement hugs the constructed enclosure;
raw unlit color preserves the native dark palette rather than inheriting the
older cool lighting receiver. The playable floor/walls remain separate geometry.
New native raster assets, exact built-in image-generation prompts, originals,
alpha and preparation manifests are retained under
`ArtSource/LobbyRestart/ApprovedConcept`. Generated enlarged pixel-style art is
sampled with nearest filtering onto declared grids; these declarations are not
proof that an image generator obeyed every requested source cluster. All imports
use nearest filtering and no mipmaps.

The compact fire's original source and eight-frame atlas are unchanged. The
same-level apron remains open behind and around it. All nine stable service IDs,
the existing opening sequence, hero art, progression and expedition behavior
remain the current game systems. Foreground masonry reveals the hero with a
masked screen-cell fade while retaining its physical footprint. Movement checks
actual world-axis masonry rectangles, finite floor and compact service blockers.
The merchant counter/base/crate rectangle is shared with actual movement.

Fresh evidence belongs under `Saved/Validation/ApprovedConcept-20261009`.
`ApprovedConceptNative06` passed all14 current native tests with zero warnings
or failures, matching the loaded module and all2813 captured inputs; all16
protected player files were unchanged. `ApprovedConceptIntegration05` passed
the actual keyboard room tour, all nine services and their menus, deliberate
keystone input, cancellation/lock guards, departure and normal return. Its701
unretouched walking frames, clean1920×1080 views, floor-hit and actual mesh-edge
projection records are retained with its report; all16 protected files remained
unchanged. The failed Integration04 keyboard tour remains recorded separately:
it caught an overly broad library pillar despite earlier native route checks.
The final reduced pillar widths, shelf/foreground reveal and corrected canopy
depth were exercised by both fresh successful runs. A new local package and
independent packaged runtime review follow; their final status is recorded
under the same evidence root, rather than inferred from editor success.

Known visual differences remain explicit: this is an original modular
reconstruction, not pixel-identical scenery. Stone fracture detail, monument
ornament, booth silhouette, book/equipment dressing and border wear differ from
the generated reference. The corrected37.45372° ground projection also makes
the room and square inlay steeper than the reference's painted28–31° edges,
as required by the user's retained game-angle instruction. Do not describe
successful geometry/logic checks as approval of every pixel or silhouette.

# Historical fresh lobby restart — October 8, 2026

The user rejected the previous lobby and requested a complete restart in a fresh
level, using Death Must Die's lobby as the close layout, scale and environmental
art reference. The lobby exception is recorded in [ArtDirection](ArtDirection.md).
This document records current implementation and known approximations. It does
not establish visual acceptance or a pixel-perfect reproduction. Character and
expedition art revamps remain deferred.

## Fresh level and state ownership

The startup and editor map are `/Game/Maps/LobbyRestart`. Its preparation script
creates a blank map instead of copying `ShoresOfStyx`, assigns the existing
native GameMode, and adds one native Arena and one PlayerStart. The saved map
report records `created_from_blank: true`, an unchanged old-map hash, and 78
authored mesh components at preparation time. This is a preparation result,
not a runtime visual review.

The existing GameMode retains ownership of launch, profiles, character selection
and run state. Lobby departure and return switch the Arena's owned stage geometry
through its existing sanctuary/expedition lifecycle rather than performing world
travel. This implementation is intended to preserve guarded run initialization,
save identities, existing service behavior and expedition state. Runtime
validation remains separate from that implementation intent. The opening flow
continues through the existing studio/title sequence into the new lobby.

Relevant sources are [prepare_lobby_restart_map.py](../Scripts/prepare_lobby_restart_map.py),
[RogueArena.cpp](../Source/ProjectRogue/RogueArena.cpp),
[RogueGameMode.cpp](../Source/ProjectRogue/RogueGameMode.cpp) and
[RogueLobbyRestartScenery.cpp](../Source/ProjectRogue/RogueLobbyRestartScenery.cpp).

## Layout and camera

[Layout-Manifest.json](../ArtSource/LobbyRestart/Layout-Manifest.json) records the
reference-derived central dial, winding entrance, achievement alcove, talent
recess, eastern equipment/books area and campfire gathering. Existing service
slots and saved identifiers retain their functions; station art and placement
are presentation changes. Approach positions and blocker radii are explicit.

The dial reference origin is Unity XY `(-2.833290577, 4.166604042)`. The conversion
uses 112.5 projected world units per reference unit and compensates for the
existing floor projection. Most outline points follow the measured inner face
of the installed reference's outside-wall collider. Two lower-platform closure
vertices, reference XY `(11.7, -7.0)` and `(5.0, -10.4)`, are estimated to close
this implementation's finite walkable area. They are not exact source-collider
measurements. Dial visible bounds are visually estimated at 450 × 230 native
pixels with a ±5-pixel measurement tolerance.

The current floor support extends that measured/estimated outline with the
central dial support (radius 565) and campfire support (radius 110). The
[geometry report](../Saved/Validation/LobbyRestart-20261008/FloorSupport/Floor-Geometry-Report.json)
records one 126-vertex exterior, zero holes and zero self-intersections, with
identical exported float32 values in the layout header, manifest and shader.
The analytic minimum floor margin is 36.996 world units around the dial and
109.867 at the fire foot. All nine service approaches have floor and blocker
clearance for a radius-24 hero. These are geometry checks; actual walking and
the final revision's rendered support remain separate runtime checks.

Lobby presentation fixes the orthographic width at 1500 and the aspect ratio at
16:9, with centered immediate player tracking. The existing three-dimensional
camera/world basis remains pitch −50°, yaw −45°. Screen-plane placement retains
the reference-derived station arrangement without changing that underlying
basis. The user's later angle correction requires the floor and actual straight
structural prop edges to agree with this project projection: world-aligned ground edges are
±37.45372° (`atan(sin(50°))`), and upright world-Z edges are vertical. Generic
26.6° sprite instructions are superseded. The dial is now a physical 1102 × 1102
circular floor plane, so its ellipse follows the preserved camera rather than
the earlier 1102 × 735 reference-ellipse compensation. The lobby override is separate from the saved
expedition zoom preference and is removed when expedition presentation resumes.
Existing character sprites retain their current appearance and scale.

The shared layout implementation is
[RogueLobbyLayout.h](../Source/ProjectRogue/RogueLobbyLayout.h); camera application
is in [RogueHero.cpp](../Source/ProjectRogue/RogueHero.cpp).

## Art and proportions

Eleven newly authored textures and independent lobby materials are imported under
`/Game/Art/LobbyRestart`. Original generated sources, the first narrow mirror,
the rejected wider mirror edit, the chosen angled mirror and quiet paving
revisions, sampling hashes, native dimensions and measured
anchors are retained in [ArtSource/LobbyRestart](../ArtSource/LobbyRestart/README.md).
No reference-game pixels are imported into production.

The shared density is 2.34375 world units per native pixel, derived from the
measured 48-PPU reference assets and the agreed projected scale. The reference
camera spans a derived 640 × 360 source-pixel view at 16:9; the 1920 × 1080
comparison displays that art scale at 3×. This is not a claim about the reference
game's internal render target.

[LobbyRestart-Manifest.json](../ArtSource/LobbyRestart/LobbyRestart-Manifest.json)
is authoritative for production canvases, alpha bounds, anchors and hashes.
[Reference-Proportions.json](../ArtSource/LobbyRestart/Reference-Proportions.json)
records exact serialized rectangles/pivots/world transforms, in-memory measured
reference silhouette geometry, active variants and composite arrangements. It
distinguishes the active scrivener achievement structure from the inactive
historical mirror, and includes the separate supporting wood/light post in the
library composite. Reference bounds and production comparison snapshots are
measurement evidence, not an assertion that every authored prop is identical.

Sprite sampling preserves source aspect ratios, transparent gutters and measured
opaque-base anchors. Import uses nearest filtering and no mipmaps. Paving wraps;
props clamp. The painted floor dial, modular columns and wall silhouettes,
localized illumination, contact shadows, eight-frame fire, smoke/embers and
spectral indicators supply the new presentation. Original decorative forms,
modular column designs and some prop silhouette proportions remain creative
liberties. Exact measured coordinates and scale relationships do not make this
new art a pixel-perfect copy. The selected mirror faces diagonally and has a
deliberately narrower silhouette following the user's steering. Its rejected
wide predecessor and the first paving source remain archived. The quiet paving
revision reduces the earlier floor's visual density.

The user explicitly retained the original pre-angle-correction Campfire and the
original natural Grotto artwork. Their guided alternatives are not selected.
Perspective checks apply to actual straight structural edges; flames, organic
rock/crystal outlines, rounded or cropped stone, cloth and curved forms retain
their natural shapes. This is not a requirement to turn organic scenery into
cuboids or to align every decorative carving with a camera axis.

The final selected-source history is indexed in
[Generation-Prompts.md](../ArtSource/LobbyRestart/Generation-Prompts.md).
The selected Library is the calibration generation; its earlier single-guide
source and the rejected shelf-target edit remain archived. Its 40.70°
generation scaffold was an empirical correction for generator flattening, not
a replacement camera. Output measurements use the actual 37.45372° game axis.

## Validation

The completed [native logic review](../Saved/Validation/Lobby-20261008/RestartNative02/NativeSummary.json)
passed all fourteen tests with zero warnings or failures. All sixteen protected
baseline files retained their sizes and SHA256 hashes, matching the original
Native01 baseline. This used NullRHI and validates logic rather than rendered
views. The earlier Native01 particle-material warning was corrected by saving
the imported material and is absent from Native02.

The [initial angle audit](../Saved/Validation/LobbyRestart-20261008/AngleAudit01/Angle-Measurements.json)
records seven generated props with at least one ground-axis mismatch and an
unmeasurable natural Grotto. The
[four first guided candidates](../Saved/Validation/LobbyRestart-20261008/AngleAudit02/ReferenceAudit-Measurements.json)
also retain measured mismatches and require further corrective generation.
These are manual source-pixel endpoint traces mapped through actual sampling
dimensions, with source hashes and native-pixel quantization allowances. They
are diagnostic evidence; a straight vertical corner alone does not pass an
asset, and an unobservable orthogonal ground pair does not pass the Grotto.

[The second guided candidate audit](../Saved/Validation/LobbyRestart-20261008/AngleAudit03/ReferenceAudit-Measurements.json)
passes the Mirror's four selected step rims. Pillar, Stash and Library still
have measured ground-axis mismatches. Mirror's constrained visible-gold-rim
pixel fits are distinguished from manual endpoints and retain their selected
pixels, thresholds and source-pixel residuals. These candidate checks precede
production import and do not establish final visual acceptance.

[The subsequent guide-only Pillar and guide/style station audit](../Saved/Validation/LobbyRestart-20261008/AngleAudit04/ReferenceAudit-Measurements.json)
passes four selected repeated Pillar base ledges. Stash and Library retain
source-angle mismatches, including the chest band at −32.48° and repeated shelf
edges at −32.14°/−30.69°. This audit separately records source uncertainty and
native quantization. A broad allowance on a tiny native face does not establish
the high-resolution source's perspective. Decorative carved surfaces are not
certified by these selected straight-edge checks.

[The single-guide Stash/Library audit](../Saved/Validation/LobbyRestart-20261008/AngleAudit05/ReferenceAudit-Measurements.json)
records the selected compact Stash's clean source seam within ±2°, while a local
source-rim discrepancy is retained below one native pixel of endpoint
displacement. The rejected Library shelf edit's
[measurements](../Saved/Validation/LobbyRestart-20261008/AngleAudit06/ReferenceAudit-Measurements.json)
record its flatter long rims; that source is not selected.

[The final Library audit](../Saved/Validation/LobbyRestart-20261008/AngleAudit07/ReferenceAudit-Measurements.json)
checks the actual 124 × 144 sample and verifies its source/production hashes
against the manifest. Selected long shelf rims map to −39.3913°/−39.2772°;
the table rim maps to −38.8654°. Their deviations are 1.9375°/1.8234°/1.4117°
and meet the stated native ±2° criterion. The top source shelf discrepancy is
2.01033°, exceeding a literal source ±2° threshold by 0.01033°. That distinction
is explicit; this is not a mathematically perfect source-raster claim. Short
cap-side traces and upright corners retain manual endpoint uncertainty and
native one-pixel quantization limits. Organic decoration is excluded from
structural-axis certification.

The earlier [SecondGame01 views review](../Saved/Validation/LobbyRestart-20261008/SecondGame01/Summary.json)
passed nine unretouched lobby views at 1920 × 1080 on the RTX 3090 with sixteen
protected player files unchanged. That run explicitly used views-only scope:
menus, interaction and departure integration were not exercised. It precedes
the final Library selection and floor support revision, so the final runtime
review must establish the resulting revision's behavior and appearance.

The [full runtime review](../Saved/Validation/LobbyRestart-20261008/FinalIntegrationMotion03/Summary.json)
passed all service menus, deliberate keystone interaction, cancel/reopen,
locked-chapter checks, guarded departure and normal return. Real keyboard
movement reached all seventeen room-tour waypoints without teleporting, with
543 captured motion frames. All sixteen protected player files remained
unchanged. This run exposed a separate visual defect: the original campfire
sprite was hidden by the opaque floor although its light and particles remained.
An earlier aggregate orange-pixel check confused embers with the missing flame;
that result is superseded by connected-flame validation.

The [subsequent rendered review](../Saved/Validation/LobbyRestart-20261008/FireDepthBias01/Summary.json)
passed nine fresh 1920 × 1080 views on the RTX 3090, with protected player files
unchanged. Its Campfire view visibly restores the original flame, logs and stone
ring. A fire-only 64-world-unit view-axis depth offset clears the opaque floor
without moving projected pixels, the physical foot, shadows, sorting anchor or
gameplay. The original fire source hash and eight-frame animation remain intact.
The active camera measures pitch −50°, yaw −45°, width 1500 and 16:9; actual
world-axis projections match ±37.45372° within 0.000014°.

Retained failed attempts include the memory-exhausted FinalIntegrationMotion01
and the obsolete blocked test waypoint in FinalIntegrationMotion02DX11. The
corrected tour in Motion03 passes; these earlier attempts are not passing proof.
Local preview packaging and its cooked-game review are recorded separately in
Saved/Validation/LobbyRestart-20261008/FinalReviewSummary.json after completion.
The first packaged run completed the full interaction and walking tour, but
its first stationary captures preceded runtime pipeline readiness and contain
blank or incomplete scenery. Those stills are rejected. The audit's initial
warmup now waits for outstanding runtime pipelines and a stable ready interval
before capturing; normal gameplay and art are unaffected by that review change.
These checks establish implementation evidence, not the user's visual acceptance
or a claim that every painted source edge has zero perspective error.
