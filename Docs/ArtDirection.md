# Art direction

## Corrected concept campfire — October 13, 2026

The user explicitly identified the missing flame-and-log fire from the approved
v8 Campfire concept. This supersedes the October 12 stone-ring hearth and its
narrow flame. The initial UI integration incorrectly retained that older fire.
Use the versioned transparent crossed-log base and eight-pose flame atlas in
`ArtSource/Campfire-ConceptV8-20261013`, registered in `Animation.json` and shared
by the lobby and character menu through `RogueCampfireArt.h`.

The log pile stays stationary. Flame sampling uses a 44×50 logical grid; logs
use 59×17. Keep nearest filtering, no mipmaps, alpha, eight frames per second
and three world units per logical pixel. The effective art canvas changes, but
saved actor transforms, native-size fields, pivots, attachments, collision,
interaction ownership and maps remain unchanged. Apply the shared geometry and
texture only to transient rendering components/materials. Do not restore the
old stone ring, including on animation pose zero.

The two unchanged image-generation outputs are imported as new assets under
`/Game/Art/Campfire20261013`; the original assets remain preserved. This is the
specific missing fire correction, not evidence of an exhaustive whole-game
visual review. The final Editor rebuild passed; `CampfireConceptV8_02` captured
27 production screens and passed 836 checks with no failures, including both
views' eight natural fire-pose observations. Build/import and visual-review
evidence is in `Saved/Validation/Campfire-ConceptV8-20261013`; the source-folder
README records registration, initial alignment correction and review limits.

## UI overhaul implementation — October 13, 2026

The user selected the subtle v8 Campfire border direction, requested preparation,
and then explicitly authorized the whole-game UI implementation. The reference is
`ArtSource/UIOverhaul-20261013/Review/Campfire-Concept-v8-Subtle-Styx.png`.
It closely preserves the preferred v4 dark ornate silhouette and palette, with
small Styx details; the dense vine experiments in v5–v7 are superseded.
Campfire and matching headers use the Equipment-family crimson banner.
Menu and panel interiors must be black, matching the approved concept. The user
explicitly rejected charcoal gray after the first runtime integration: never
use charcoal/gray as a UI background fill. Use opaque black for reading surfaces
and black for dimming overlays; preserve intentional firelight, authored art,
rarity colors and readable text. This rule applies throughout the game, including
Campfire, Settings, item wells, tooltips and compact HUD backgrounds.
Character trait frames are neutral diamonds with upright icons. Equipment
frames communicate actual rarity; focus highlights the existing rim, with a
separate equipped badge and no floating corner focus chevrons. Protect the
existing full power-selection paintings and approved character art.

The user subsequently requested a more pixelated reusable banner and reaffirmed
the existing pixel-art standards. Equipment/power glyphs retain the 32×32
effective budget and 12–15% per-side padding below. Border/banner shells have no
single documented numeric grid; verify their authored clusters at matching
display sizes, with nearest filtering, no mipmaps and complete silhouettes.
Do not apply character world density or whole-screen pixelation to menu art.

The five preserved RGBA sources in `ArtSource/UIOverhaul-20261013/Implementation/`
are imported under `/Game/Art/UIOverhaul20261013`; source hashes and verified
texture settings are recorded in `Saved/Validation/UIOverhaul-20261013/AssetImport.json`.
Runtime consumers now use explicit menu, panel, button, slot, neutral-trait and
protected-power-card roles. Large ornaments retain their proportions; compact
panels use plain rails and buttons retain fixed endcaps. Full power paintings
remain separate. Equipment/Mastery sampling is retained, and ordinary Power/Pan
glyphs now use a 32×32 texel-center batch instead of direct high-detail draws.

Implementation and bounded validation are complete. The final Editor build
succeeded (`Build-Final-Succeeded.log`); `Native02` completed 37 tests with zero
failures: 35 clean passes and two passes with warnings from transient fixtures
without authored props. The rendered suites passed 3,906 checks with zero failures
and produced 219 production PNGs across five unified-menu runs, three Settings
runs and a fresh-launch run. All 181 protected files and five source hashes
remained unchanged. `Saved/Validation/UIOverhaul-20261013/Summary.json` links the
reports and exact visual-review scope; `Docs/UIOverhaul-20261013.md` records the
consolidated evidence and limits. Reviewers inspected the documented samples,
not every PNG. This is automated and documented visual validation, not separate
final user acceptance, exhaustive viewport coverage, human-controller hardware
testing, gameplay/balance certification or a rebuilt packaged release.
This UI implementation does not complete the historical illustrated Spirit Wings overhaul.

## Approved playable character revision — October 12, 2026

The user approved all four animated characters in
`ArtSource/CharacterPreview-20261012/Character-Preview.html` and explicitly
authorized production integration. The final preview manifest is the source
of truth: Atalanta includes the shorter braid and calm replacement idle;
Hecate floats with her approved costume; Hoplite uses the corrected separate
spear and shield grips; Keiana uses the wild wolf silhouette and large sword.
Preserve the corrected per-state sources, masks, foot anchors and native
sampling rather than reverting to an earlier whole-sheet generation.

Each character has four poses for idle, move, attack, dodge, hit and death.
These approved native samples put human bodies at roughly 40–43 pixels high
and Keiana at roughly 33. The shared production scale is three world units
per logical pixel; transparent padding and extended weapons do not shrink
the body. This specific approved character revision supersedes the earlier
approximate 32-pixel character target. Keep genuine alpha, nearest sampling,
no mipmaps, stable feet and the existing mirrored-facing convention.

Integration retains the gameplay camera, collision, combat release timing,
stats, character names and stable identities. Keiana remains `StyxWolf` and
Hoplite remains `FallenHoplite`. This is part of the current pixel presentation;
it does not complete the historical illustrated Spirit Wings overhaul.
Production files and validation evidence are recorded in
`Docs/ApprovedCharacters-20261012.md`.

## Reference-shaped Settings menu — October 12, 2026

The user requested the supplied Death Must Die menu's layout, scale and
interactions for the new Settings menu, themed to the current volcanic title.
Use a narrow centered category frame and a broad, consistently sized category
panel, large serif labels, diamond switches, thin long sliders, bottom help,
lower-left Reset and bottom-center Back. Obsidian reading surfaces, crimson
recesses, weathered Greek bronze, ivory text and amber focus belong to Styx.
The implementation reuses existing original frame and ornament artwork.

Opening Settings from the title retains its animated volcanic background;
lobby and paused-descent entries retain their own dimmed scenes. This revision
does not change world cameras or the title's open-text Play/Settings/Quit.
`Docs/SettingsMenu.md` records the supported controls and reference dimensions.
Actual render and interaction evidence is kept under
`Saved/Validation/SettingsMenu-20261012`; implementation and user acceptance
remain distinct. This is part of the current pixel presentation, not completion
of the historical illustrated Spirit Wings overhaul.

## Approved background pixel repaint — October 12, 2026

The user requested a complete pixel-art repaint of the existing asymmetric
background, preserving its composition 1:1 and matching the placed props'
material definition and apparent pixel density. The user approved the resulting
repaint and requested implementation. Its production source is
`ArtSource/LobbyRestart/Background-Pixel-20261012/Background-Remade.png`.
The built-in image tool used the original background as its exact layout
reference and `Forge-Aligned.png` as a texture/style reference. The complete
prompt is preserved beside the repaint. The original sources and generated PNG
remain unaltered; the repaint retains the original 1672-by-941 RGB dimensions.

The repaint strengthens stone planes, paving joints and cavern facets with
stepped pixel clusters; its highlights are somewhat warmer and brighter.
`Review.html` compares both backgrounds with the unchanged v6 prop/player
placement and has matched floor, portal-wall and cavern details, logical-grid
sampling, and alignment overlays. The approved preview and production material
use the 896-by-504 logical grid at three world units per pixel, with nearest
sampling and no mipmaps. This supersedes the original full-detail background
sampling while preserving its exact canvas registration.

Independent visual review found no macro layout drift. Nineteen local template
comparisons peak within one source pixel per axis (under 0.76 logical pixels
diagonally); `Alignment-Review.json` records the method and limits. This supports
close source-image registration, not exact identity of every painted edge.
Browser review and saved comparison screenshots are complete. The preview uses
the v6 static fire and Golden Light frames, not the later animated runtime fire.
`Scripts/import_lobby_pixel_background.py` updates only the existing
`T_Background` and `MI_Background` assets. It backs up both packages and verifies
all 75 other lobby, map and character assets remain byte-identical. No map is
loaded or saved during import, preserving manual placements. The full lobby
importer shares the approved source and sampling configuration so reimports
retain this treatment. Import evidence is in
`Saved/Validation/BackgroundPixel-20261012/Import.json`. The `Views01` engine
review passed at 1920x1080 with zero failures and all sixteen protected player
files unchanged. The full-room overview and nine service views were visually
reviewed for pixel consistency, alignment and missing textures. The unchanged
engine overview is also saved as `Lobby-Implemented.png` beside the source.
This is static rendered validation; it does not expand movement or occlusion
coverage beyond the existing gameplay checks.

## Lobby and menu polish — October 12, 2026

The user approved the asymmetric lobby's placement and requested a focused
polish pass: animate its approved coarse red/orange/yellow campfire flame,
reuse that fire and its dark stone ring in the Campfire character menu, enlarge
the interaction text, use a red input glyph in a dark bronze-edged square, and
replace the visibly patched menu banner with a complete authored silhouette.
This supersedes the static flame and borderless input treatments below.

Keep the hearth stationary and preserve all saved prop transforms, attachment
relationships, scales and pivots. World and menu must share the same flame
frames and timing. Animation changes the flame silhouette, not the ring's size
or position. Both presentations retain the lobby's coarse logical pixel grid.

`RogueCampfireArt.h` defines the shared eight-pose, eight-frames-per-second loop.
Pose zero uses the exact approved `Flame.png`; the other seven use registered
rectangles from the unchanged image-tool output under
`Asymmetric-Layers-20261010/FireAnimation-20261012`. The adjacent manifest records
source hashes and eight distinct silhouettes sampled on the 22×37 native grid.
The lobby changes only its transient material's `AtlasTexture` and `Crop` using
the platform clock. The menu samples those same rectangles and logical pixels,
over the unchanged 59×42 `Hearth.png`. `Scripts/import_campfire_loop.py` imports
only `T_FlameLoop` and verifies existing lobby assets and maps stay unchanged.
Verification previews are generated from this sampling definition; completed
production captures are recorded in `Saved/Validation/UnifiedUI/Polish02`.
Its 27 images passed 638 bounded checks, including natural flame poses, actual
keyboard/controller interactions, Dealer actions and enlarged text at small
and ultrawide resolutions. All protected player files stayed unchanged. The
editor build and 13 targeted native tests passed; the native tests cover dealer
transactions, persistence/rollback, shared geometry and lobby interactions.
These are rendered and automated checks, not a human-device or balance test.
The adjacent `Fire-Visual-QA` review shows eight visibly distinct flame poses in
each view with a stationary stone ring. Its GIFs sequence independent engine
observations; they are not continuous screen recordings or retouched artwork.

The new blank heading is `ArtSource/UIPolish-20261012/MenuBanner.png`, generated
with the built-in image tool; its exact prompts and original are adjacent.
It has continuous top and bottom bronze rails and intact laurel ends. Draw the
complete silhouette once with nearest filtering. Titles and meaningful
subtitles remain live text; do not reconstruct the border from strips or remove
a hanging section from the old painting. Dark crimson, olive and aged bronze
remain the menu palette. Engine validation is recorded separately from user
visual acceptance.

The Shady Dealer uses a three-column stock grid with separate comparison,
purchase and footer areas. The user chose paid refresh and delegated its price:
the initial cost is 50 obols, configured by `ShadyDealer.RefreshCostObols`.
Display the price on Refresh and its availability reason beside the balance.
Paid refresh replaces the current offers, including sold slots; owned gear and
the existing qualifying-run free refresh are preserved. Saving stock and payment
must succeed together, with both restored on failure. Keep the displayed stock
rotation as the transaction quote until the replacement stock is rendered.

## Selected asymmetric background and separate prop art — October 10, 2026

The user selected `ArtSource/LobbyRestart/Concept03-20261010/BackgroundReview/`
`Map-03-Asymmetric.png` and requested matching separate prop images placed over
that exact background. This is the current lobby art target. The preceding
requests require a darker, grungier pixel treatment, clean structural angles,
purposeful wall pillars, and no stairs or raised platforms anywhere. Earlier
visual directions below remain historical context.

The art review is in `ArtSource/LobbyRestart/Asymmetric-Layers-20261010/`.
Its background is byte-identical to the selected map. Ten independent transparent
prop/effect layers include the forge, canopy, portal, furniture, and separate
campfire flame. `Layout.json` records selected files, crops, sizes, foot anchors,
and stable service IDs. The layered HTML preview includes an unchanged frame
from the actual Hoplite production sprite to check scale. It samples props at
the existing three-world-units-per-logical-pixel density. Camera construction
guides use the retained -50/-45 camera and +/-37.45372-degree ground axes;
painted edges have practical raster review, not exact geometry certification.

The initial passes were art compositions for review, with implementation held
while the user cleaned the art. On October 11 the user approved the complete v6
composition and requested the same scale and placement in the editor, with all
props separate and manually movable. This authorizes the saved actor scene
described below; it does not change gameplay/save identities.

The user then rejected the first prop composition as too small and disconnected
from the room. The v2 art review enlarges the stations by approximately 1.3–1.7x
according to their function, brings the portal and canopy against the left
masonry, and groups the cabinet, rack, forge and chest along the right edge.
The actual player dimensions stay unchanged; its reference is placed beside
the forge to assess usable work-surface height. `Player-Hub-Preview-v2.jpg`
and `Layout-v2.json` record this revision; the first JPG and layout are retained.

The user explicitly wants to move these props in the game editor once the hub
is implemented. Use independently selectable placed actors with editable
transforms and stable foot pivots, preserving the separate background and PNG
assets. Keep manual placements authoritative across construction and play;
do not reset them from a hardcoded layout. The hearth and flame may share a
movable parent while retaining separate art. Only the review JPG is flattened.
These are implementation requirements, not a claim that editor support is built.

The user next restored the original Golden Light difficulty effect to the center
of the trident. V3 replaces the side difficulty lantern with the original gold
shaft/motes and double ground ring, using `DifficultyLight` unchanged. Both
effect components anchor at native (482,334) on the selected background. Other
v2 props, player scale and placements stay unchanged. The review frames evaluate
the existing `M_GoldenDescent` and `M_GoldenGround` analytic material equations
at time zero, with the original dimensions and tint; they are not AI redraws.
`Player-Hub-Preview-v3-Golden-Light.jpg` records the static placement. Reuse the
existing eight-second material animation and local light during implementation,
under one independently movable difficulty actor. The JPG does not reproduce
Unreal's animated lighting or tonemapping, and no engine integration is claimed.

In v4 the user placed the Achievement Mirror on the marked wall section between
the center pillar and the blessing cabinet. Its native foot is (466,204), with
the existing size preserved and a reversible horizontal facing transform to
follow that wall's up-right axis. `Quest.png` remains unchanged; `Quests` stays
the service identity. `Layout-v4.json` and `Player-Hub-Preview-v4-Mirror.jpg`
record the change. Other v3 placements remain unchanged.

In v5 the user moved the campfire to the pink mark on the open left floor.
The stone ring/flame center is native (168,332): Hearth foot (168,347), Flame
foot (168,332), preserving their relative offset and sizes. `Layout-v5.json`
and `Player-Hub-Preview-v5-Campfire.jpg` record the placement. All other v4
props and the central Golden Light remain in place.

In v6 the mirror moves slightly forward and down from the wall lip, to native
foot (470,212), retaining its size and facing. `Layout-v6.json` and
`Player-Hub-Preview-v6-Mirror-Adjusted.jpg` record this art-only correction.
All other v5 placements remain unchanged.

### Approved v6 editor assembly — October 11, 2026

The implementation uses `Layout-v6.json` as its placement source and
`Scripts/build_asymmetric_lobby_layout.py` for the shared native-to-world
registration, room boundary and initial service approach coordinates.
`Scripts/import_asymmetric_lobby.py` imports unchanged source PNGs into
`/Game/Art/LobbyRestart/AsymmetricV6` and assembles `/Game/Maps/LobbyRestart`.
The earlier map is backed up before first replacement. Re-running the importer
preserves existing actor transforms instead of resetting the approved layout.

Each prop is a saved `ARogueLobbyProp` actor with an editable foot transform,
size, pivot, material and local interaction/contact geometry. The background
is separate. Hearth and Flame are separate attached actors; Golden Light has
two components under one independently movable actor, using the original
animated materials. The Forge source remains one compound workshop image.
An editor-only player sprite provides the original scale reference and is
hidden in gameplay. The approved flame image remains a static pose; it has not
been replaced with an incompatible animation.

The matching overview camera uses width 2688 and the retained -50/-45 basis;
gameplay retains its existing 1500-width presentation. Saved prop transforms
drive runtime service positions and contacts. Construction, loading and lobby
transitions must preserve manual changes. `Open-Lobby-Editor.bat` opens the
scene and pilots its composition camera. Verification evidence belongs in
`Saved/Validation/AsymmetricV6-20261011`; only completed reports establish a
successful engine import, render or persistence check.

Completed verification: the saved scene matches all twelve approved actor
positions, sizes and pivots. A separate map copy retained an edited mirror
transform and the hearth/flame attachment after saving and reopening in a fresh
engine process. The four focused engine tests passed without warnings, covering
saved-prop navigation, construction/lifetime, interaction offsets and expedition
return. `Views1920Final` passed the rendered review at 1920x1080, including all
nine service views and the full-room overview; all sixteen protected player
files were unchanged. `Player-Hub-Editor-v6.jpg` is a format conversion of that
unretouched engine overview. Runtime gold/portal material lighting can differ
from the earlier static art JPG. These checks do not certify every possible
manual arrangement or every behind-prop occlusion path.

The October 11 layering correction draws the Achievement Mirror behind the
Golden Light shaft, so the beam blends over the mirror. Ordinary props and the
player retain their foreground layer; the floor ring remains behind them.
No image, camera, scale or actor placement changed. The background-only build
and offscreen `Saved/Validation/MirrorLight-20261011/Layering` review passed,
with the saved map and protected player files unchanged. The already-open
editor was left untouched. After it is closed, `Open-Lobby-Editor.bat` restores
the normal module build when needed and opens the corrected scene; it never
closes a running editor.

The normal editor module was subsequently rebuilt after the existing editor
closed. `UnrealEditor.modules` now points to `UnrealEditor-ProjectRogue.dll`,
so ordinary project launches also receive the mirror-behind-light correction
and no longer depend on the temporary suffixed validation module.
The `MirrorLight-20261011/Canonical` offscreen review passed on that normal
module, with all sixteen protected player files unchanged.
`Mirror-Behind-Light-Verified.jpg` shows its unretouched mirror approach view.

## Original Styx style, whole-room cohesion — October 10, 2026

The user rejected the latest lobby as nonuniform and unlike the original game,
explicitly identifying residual earlier prompts. This is the current style
authority and supersedes the Death Must Die imitation, mirrored-red, blue-purple
stone and isolated step-matching directions below. Keep those entries as history,
not simultaneous requirements. Preserve the current room layout and functioning
services while replacing the incompatible visual family.

Use the actual October 8 opening menu, original sanctuary and Shores of Styx
gameplay, together with `PixelOverhaul/Environment/Prepared` production art:
charcoal/olive paving, warm aged limestone, bronze, olive ivy, large connected
pixel clusters, strong light/mid/shadow planes and dark contact shadows. The
menu's crimson lighting belongs to its volcanic scene; it is not a lobby color
requirement. Reuse the original 128-pixel paving at 384 world units. Author
missing props to the original style rather than stacking prior concept styles.

Preserve the -50/-45 camera, 1500 gameplay width, 16:9, service positions,
heroes, original fire and save identities. Check new rigid artwork edges against
the actual +/-37.45372-degree projection; organic shapes retain natural forms.
The exact executable brief is `ArtSource/LobbyRestart/OriginalStyle-20261010/`
`Implementation-Prompt.txt`. New source art and fresh validation are versioned
under `OriginalStyle-20261010`. The seven redrawn props, original paving,
subdued cavern, original brazier and warm limestone construction are implemented.
Fresh Full02 engine captures record the whole room and nine gameplay views;
technical verification and user visual acceptance remain separate.

## Floor matched to monument steps — October 10, 2026

The user requested that the floor match the stone of the upper-left monument
steps in their cropped screenshot. That stone is the material authority:
blue-violet faces, broad restrained lavender highlights, chunky shallow bevels
and deep navy joints. Replace the previous thin-rim paving treatment while
retaining coarse arcade pixels and the existing camera projection. Keep the
mosaic's ground sampling continuous with the surrounding floor. This is a
floor-material revision; the monument, pillars, layout and fire stay as approved.
Source and screenshot evidence live in the matching
`StepMatchedFloor-20261010` art and validation folders. Record implementation
and actual engine review separately from user visual acceptance.

The floor-only implementation uses `Floor-Generated02.png` unchanged, with
640 by 768 world-unit repeat and the original three-world-unit sampling.
Views02 records the comparison beside the monument: exposure 0.60 and tint
(1, 0.94, 0.83) bring the raw generation into the step palette. The floor and
mosaic use one shared paving treatment; the inlay artwork itself is retained.
The import verifies all other lobby art assets remain byte-identical.

## Floor and pillar refinement — October 10, 2026

The user explicitly requested completion of the previously simplified floor
and pillars. Replace the small repetitive paving with broad varied slate slabs,
quiet wear and sparse fractures. Give the structural piers readable stone
courses, worn profiles, carved Greek bands and restrained edge highlights.
Use the same dark palette and coarse pixel clusters as the latest reference;
preserve the camera, service positions, floor boundary, original fire and heroes.
The paving beneath the square mosaic must remain continuous with the room.
New source textures and exact prompts belong in
`ArtSource/LobbyRestart/StoneRefinement-20261010`; rendered comparison and fresh
build evidence belong in `Saved/Validation/StoneRefinement-20261010`.
This direction requires actual gameplay-scale visual review, independently
of source import, angle measurements and functional test success.

The implemented pass uses the unmodified generated Floor-Generated02 and
Stone-Generated01 sources. Gameplay review reduced the paving repeat to 512 by
768 world units, paving contrast to 0.65 and structural contrast to 0.24, preserving three-world-
unit sampling. Pillars now have separate uneven courses, recessed joints,
chipped shoulders, sparse fractures and carved Greek collars within their
existing footprints. Views03 records the reviewed engine appearance; it does
not imply the user has accepted a literal one-to-one visual match.

## Reference sanctuary and original arcade style — October 9, 2026

The user rejected the mirrored-red implementation's visual execution and
authorized the latest prompt: recreate the supplied compact sanctuary image's
style and layout while restoring the original game's deliberate pixel clusters,
material contrast and arcade readability. The new reference is preserved in
`ArtSource/LobbyRestart/ArcadeSanctuary-20261009/Reference.png`.
This supersedes the mirrored elongated cavern, circular court and red theme.
Use a square Greek trident/laurel mosaic, teal canopy at the back, monument
upper-left, green portal left, equipment upper-right, merchant/chest/library
right and original orange campfire on the broad lower apron. Enclose the room
with dimensional ruined masonry and natural cavern silhouettes.

Retain the orthographic -50/-45 camera, 1500 gameplay width and 16:9. Ground
world-axis edges project at +/-37.45372 degrees; the reference's shallower
painted edges must be reconciled without changing this camera. Compare native
artwork with the opening menu, original sanctuary and first-level captures.
Target coarse intentional pixel clusters near the original environment's
3 world units per logical pixel, with transparent dimensional authored props,
grouped shadows and highlights, sparse wear and localized warm illumination.
Keep characters, original fire animation, service/save identities and expedition
behavior intact. Functional test success is distinct from visual acceptance.
This entry records the authorized work in progress, not a completed visual match.

## Mirrored Death Must Die lobby, red theme — October 9, 2026

The user explicitly restarted the concept direction: use Death Must Die's
actual lobby layout and art as closely as possible, mirror the entire layout
horizontally, and replace green/teal accents with red. This supersedes the
recent requests to differentiate the concept through an invented Greek
memorial, river/laurel mosaic or compact sanctuary. Preserve dark blue-charcoal
stone, burgundy/oxblood fabric, localized crimson energy and natural orange fire.
The user approved this concept and explicitly requested its implementation
in-engine on October 9: "Honestly I really like that, let's move forward with
that in engine." The mirrored red lobby is now the implementation target.
This approval supersedes the earlier concept-only scope. Keep historical
concepts and validation receipts separate from new implementation evidence.

Candidates are in `ArtSource/ArtDirection/Lobby-DMD-Mirrored-Red-20261009/`:
`Lobby-Overview.png` and `Lobby-Gameplay-Closeup.png`, with exact prompts and
generation provenance. Services are west, monument/dealer northeast, spectral
recess northwest of the court, campfire southwest and entrance southeast.
The new guide mirrors measured reference station offsets at uniform scale0.72.
It retains the actual -50/-45 camera and analytically verifies95 structural
edges. Its cavern boundary is an observed topology approximation, not a copied
collision polygon or exact reference-ground extraction.

The separate `Review/Perspective-Trace-Review.html` overlays target directions
on the unmodified generated artwork and reports remaining mismatches. The
overview circle ratio is approximately0.763 versus the target0.766, but sampled
rigid edges remain about30–31 degrees versus37.45372. Landmark scale/position
drift, especially the monument, is also recorded. Neither candidate is a
literal1:1 or camera-certified production asset; use the analytic guide for
geometry and resolve these deviations before implementation. The close-up is
a generated reframing, not an exact cropped proof of the overview. The user
accepted the visual direction; exact in-engine projection, routes and rendering
still require fresh validation. Preserve the original camera and native density,
all service/save identities, characters, expedition systems and original fire.

## Camera-led architectural cleanup — October 9, 2026

The user requested a further move away from Death Must Die, alignment to our
actual camera, and removal of stairs or pillars without a structural purpose.
The latest concept uses a continuous level floor, broad Greek ruin walls,
wall-integrated memorial and doorway, one teal awning, open eastern service
furniture, a natural log fire with an open approach, and a connected southwest
causeway. Remove ornamental isolated columns, duplicate terraces and stair runs.

The candidate is `ArtSource/ArtDirection/Lobby-Styx-Camera-Revision-20261009/`
`Lobby-Overview.png`, with prompts and a perspective review alongside it. Its
`Guides/` directory contains a reproducible analytic construction reference from
`RogueWorldProjection.h`: orthographic pitch -50, yaw -45, ground axes
plus/minus37.45372 degrees and circle height/width0.766044. The guide's45 recorded
structural edges pass analytic checks. A first generated shallow-angle version
was rejected before a new guide paint-over and local cleanup passes.

The selected illustration's measured circle ratio is approximately0.7694.
Four manually sampled rigid edges remain approximately0.9–3.1 degrees from the
exact target, with endpoint uncertainty of about3 pixels. These measurements
show improved alignment, not exact raster or production certification. Preserve
the analytic guide as the construction authority; generated painted edges must
not override it. This entry records a concept revision only, not implemented
game changes, tested routes or final visual approval.

## Styx identity and modest layout revision — October 9, 2026

The user described the preceding Death Must Die layout concepts as "WAY better"
and requested creative freedom to bring them closer to our own style, with a
small layout adjustment. Preserve that successful dark, spacious branching
cavern as the foundation. The new candidate pass introduces a circular Greek
river-and-laurel mosaic, a broad stele memorial, a shifted teal canopy, a thick
stone-framed sea-green doorway, staggered eastern services, a campfire terrace
moved inward and a small glimpse of Styx water below the entrance. Keep the
original camera, natural organic forms and coarse pixel-art intent.

The revised overview, matching close-up, exact prompts and provenance are in
`ArtSource/ArtDirection/Lobby-Styx-Revision-20261009/`. Prior concepts remain in
their original folder for comparison. The user's positive feedback concerns
the preceding foundation; the new revision is a concept candidate awaiting
visual review. It does not record implementation, final approval, exact angle
verification or a change to the production lobby.

## Death Must Die layout concept revision — October 9, 2026

After the canopy implementation, the user requested a new concept pass much
closer to Death Must Die's actual lobby layout and art. The new target is an
elongated, branching cavern spanning several gameplay screens: a circular court
left of center, a separate upper-left monument/dealer bay, a spectral recess
above-right, a distant eastern merchant/storage/library/armory wing, a lower
campfire alcove, a broad southeast forecourt and a long southwest entrance.
Use actual recording frames and the inspected installed cavern ground as the
layout reference. The current compact square room is not the layout target of
this concept revision. Preserve the user's dark grading, larger pixel clusters,
dimensional props, natural organic forms and restrained Greek details.

Two candidate images and their exact generation prompts are saved under
`ArtSource/ArtDirection/Lobby-DMD-Layout-Concepts-20261009/`:
`Lobby-Overview.png`, `Lobby-Gameplay-Closeup.png` and `Generation-Prompts.txt`.
They were generated with the built-in image tool using local reference images.
The overview studies topology and spacing; the closer image studies art at a
more readable gameplay scale. These are generated concepts, not user-approved
replacements or evidence of an implemented scene. Both output images are
1672x941; the native canvases requested in their prompts are visual targets,
not verified pixel grids. The original -50/-45 camera remains the construction
constraint. Any implementation must establish exact structural traces, native
pixel density, dimensions and walking routes independently; no generated image
certifies those properties. Existing production assets remain recorded below.

## Canopy style match — October 9, 2026

After the six-prop fixed-guide pass, the user rejected the retained teal canopy
as sticking out from the rest of the lobby. Rebuild this Dealer installation
using the same original camera, native pixel density, dark stone/timber palette
and grouped coarse detail. Keep its recognizable teal cloth, natural sagging
folds and ivy, connected supports, table and restrained bronze goods. The pale
finely illustrated old Tent sprite is now a historical reference rather than a
production asset to preserve. This latest instruction supersedes its prior role
as a retained visual-quality benchmark.

Keep Dealer's stable identity, original ground foot, interaction approach,
surrounding routes, original fire and the existing six
native assets. Trace genuinely straight support and table edges against the
-50/-45 camera; cloth and foliage retain natural forms. Capture the finished
geometry directly at its declared native canvas with density2.34375, avoiding a
detailed painting reduced afterward. This entry records the authorized pass;
implementation, actual screenshots, checks and final user acceptance remain
separate and must be recorded after completion.

The user then rejected the first168x192 grayscale canopy guide as very incorrect.
Its arbitrary legacy support positions produced a tilted strip with a tiny table,
rather than a substantial covered stall. That guide is a rejected diagnostic,
not an approved foundation. Redraw coherent front/back roof depth, overhang,
connected aligned supports and a substantial table beneath. Canopy-specific
support placement/collision may be revised together to achieve this geometry;
retain the service identity/foot and verify the surrounding walking routes.
The cloth remains natural, while rails, caps and table sides use real projected
structural directions. Judge the corrected shape before capturing final art.

The corrected Guide03 is now implemented as sixteen rigid cores with a natural
cloth loft, rear curtain and short valance. CanopyNativeBake01 captured the
completed geometry directly at168x192, with the original camera and density.
The actual render was inspected and selected for Canopy-only import: the broad
teal roof, exposed counter, dark fluted supports and grouped ivy replace the
retained painting. The new native texture has been imported with nearest
sampling and no resizing. The original six native entries and files are
preserved. Dealer's old circular blocker is removed; four actual supports and
the190x96 counter at local offset(0,-80) define its walking bounds. Fresh runtime,
test and package evidence is kept under Saved/Validation/CanopyMatch-20261009;
these implementation records do not assert final visual acceptance by the user.

## Fixed construction-guide foundation — October 9, 2026

The user specifically approved the coarse grayscale Library construction image
(`ArtSource/LobbyRestart/DimensionalPass/Guides/Library-Projection112x128.png`)
as the foundation for the furniture. Preserve its exact cabinet proportions,
deep sides, thick projecting shelves, book volumes and world-axis orientation.
Apply dark aged wood, restrained bronze, Greek carving and grouped native pixel
detail to that geometry. Do not let a generated whole-object painting redraw the
approved structural edges. Actual meshes derived from the guide are authorized;
natural cloth, flames, vessels and damage retain their appropriate shapes.

The user's approval concerns the foundation and pixel scale. It does not assert
that a finished colored cabinet or the remaining replacement family has already
been implemented or visually accepted. The generated Library painting is retained
as an unused material/content reference, rather than as the structural template.

The user also rejected the generated monument after viewing its actual game
capture and requested this same pass with the original angles. Rebuild its steps,
thick carved columns, cap, recessed bronze centerpiece and relief from the exact
Monument construction guide. Preserve a dimensional Greek design and larger pixel
detail. The generated source05 sprite and its selected-edge passing measurements
remain historical evidence only; they do not constitute visual acceptance or
permission to retain that rejected monument as the final replacement.

The current source implements all six props as guide-derived world geometry,
with original native64px repeating surfaces, dark coarse contents and an
independent material. Exact runtime core bounds, camera/mesh projection and
visible pixel traces are checked separately; style and user acceptance remain
distinct. `Docs/LobbyRestart.md` records this replacement before the historical
flat-panel reconstruction, and fresh validation is kept under
`Saved/Validation/DimensionalPass-20261009`.

The first actual fixed-guide family preview verified all47 rigid cores and the
original projection. Its materials remained too plain beside the preserved
canopy, so a further coarse surface/decorator pass is in progress. Direct native
pixel captures are rendered from the actual completed geometry at each guide's
declared canvas and exact camera/pivot; they are not high-resolution pictures
reduced afterward. The inspected Run02 native captures are selected for complete
2.5D production presentation with the registered physical scaffolds retained.
Nineteen selected long native raster edges pass the one-pixel limit; the short
Chest vertical remains unverified. Clean alpha and capture containment passed.
Runtime imported-size, ordering, floor contact, traversal and the fresh build
have separate evidence. These measurements do not imply user visual acceptance.

## Dimensional lobby asset replacement — October 9, 2026

The user rejected the flat achievement, library and equipment panels, simple
merchant and organic portal silhouette in the current playable reconstruction.
They authorized a major replacement pass using complete dimensional pixel-art
props, with the existing teal canopy as the visible-depth benchmark. Move the
red flag to the bottom entrance boundary. Replace the upper-left installation
with a substantial Greek monument; replace the shelves, equipment furniture,
merchant, chest and portal with cohesive assets showing tops, sides, thickness,
recesses and grounded supports. Convincing2.5D pixel art and selective geometry
are allowed; frontal posters and generic boxes with flat front textures do not
satisfy the requested appearance. Preserve natural organic shapes.

This is the requested next pass, not a claim that those replacements are already
implemented or visually accepted. The selected concept below still guides room
composition, dark grading and Greek design, while this latest asset instruction
supersedes retention of the rejected flat monument and organic portal artwork.
Retain the camera, coarse native pixel scale, square mosaic, original fire,
open walking routes and existing service/game/save identities. The executable
pass is recorded in
`ArtSource/LobbyRestart/DimensionalPass/Approved-Replacement-Prompt.txt`.

## Chosen lobby concept — October 9, 2026

The user selected the earlier open-campfire overview, generated as
`exec-aff26c82-84d9-4758-a16d-f73cb1b64179.png`, as the authoritative visual
reference for the next complete lobby rebuild. Its unchanged project copy is
`ArtSource/ArtDirection/LobbyRestart-Approved-Concept-20261009.png`
(SHA256 `cdf20b6dd78f5130c15110b8ee3bd7e4df00fb40d1af2f930e02ec668c8bb740`).
This is approval of the concept, not an assertion that the playable lobby
already reproduces it.

Match its room composition, dark blue-charcoal grading, enclosed cavern
architecture, detailed coarse pixel clusters, teal canopy, right-side services,
original upper-left monument, flat square Greek meander/trident/laurel mosaic,
and broad continuous campfire apron. This explicit selection supersedes the
later circular mosaic and replacement memorial-shrine concept. Preserve the
original approved fire artwork and natural organic forms.

The requested 1:1 reconstruction remains subject to the user's retained
original-camera requirement: pitch -50 degrees, yaw -45 degrees, orthographic
width 1500 and 16:9. World-aligned rigid ground edges project to +/-37.45372
degrees and upright edges remain vertical. The concept's painted floor edges
are not proof of that projection; manual traces show a shallower mosaic.
Preserve its chosen composition and visual design while correcting structural
perspective for the actual game camera. Require recorded source/native pixel
edge traces and unretouched in-game projection checks before accepting each
structural asset. Do not change the camera or certify organic contours as
orthogonal ground edges.

The consolidated implementation prompt is retained at
`ArtSource/LobbyRestart/ApprovedConcept-Rebuild-Prompt.txt`. The approved scene
is now reconstructed in the fresh LobbyRestart map with world-axis procedural
masonry, a continuous floor, broken enclosure, native slate surfaces, a flush
Greek inlay, original ornament panels and the retained fire/hero art. Actual
views and geometric traces are recorded under
`Saved/Validation/ApprovedConcept-20261009`; `Docs/LobbyRestart.md` distinguishes
implemented behavior, fresh validation results and remaining visual differences.
This implementation record does not imply user visual acceptance or a
pixel-identical copy. Final playable verification is recorded separately.

## Fresh reference-matched lobby restart — October 8, 2026

The user rejected the authored lobby below and requested a complete restart in a
fresh level, matching Death Must Die's lobby layout, proportions, framing and
traversal directly, with near-matching newly authored environmental art and
limited decorative liberties. This is an explicit lobby-only exception to the
previous art protocol, layout, camera, density and scenery reuse requirements.
Character and expedition revamps remain deferred. The existing opening sequence,
gameplay, profiles and stable identities remain in scope for preservation.

The replacement is under development; this entry records the requested direction,
not visual acceptance or completion. The historical authored lobby below is
superseded. Reference evidence comes from the supplied October 8 17:29:52 recording,
the live game and read-only installed scene/asset metadata. The comparison viewport
is 1920 by 1080, 16:9; this is not a claim about internal art or render resolution.

The subsequent user instruction requires all new assets to follow the original
game camera angle. Preserve pitch -50 degrees and yaw -45 degrees. Rigid world
X/Y ground edges project to +/-37.45372 degrees; vertical world edges stay
vertical. Generated asset perspective must be checked with recorded pixel
traces and actual camera projection evidence. Generic2:1 isometric prompts
do not establish alignment. The circular dial uses a square physical footprint
so its ellipse follows this camera. Reference proportions remain a layout guide
where they conflict with this later camera-alignment requirement.

The user clarified that these checks apply to genuine straight structural edges,
not to turning organic elements into boxes. Preserve natural stone shapes,
curved carvings, hanging crystals, cloth folds and the original fire artwork.
Organic contours and rotated decorative forms do not all follow world X/Y axes.
The rejected cuboid fire experiment and boxed grotto scaffolds remain historical
inspection experiments only; they are not production replacements.


## Authored lobby overhaul — October 8, 2026

The user approved a complete lobby rebuild after reviewing the two Death Must
Die lobby recordings. Their composition, dark atmosphere and interaction
hierarchy guide this work. All new scenery is original Chronicles of Styx art;
reference-game art, symbols and textures are not imported.

The finite refuge uses cool dark slate, charcoal temple edges, restrained aged
bronze, warm campfire/forge/candle illumination and sparse jade or blue spectral
accents. An open engraved ritual court separates peripheral services. The upper
Achievement Mirror opens existing account achievements and mastery. Campfire
character selection occupies the lower left; broad lower-right stairs lead into
the Descent Pool. Equipment, talents, Forge, difficulty, blessing charges and
Dealer retain their established routes, IDs, prices, rewards and mechanics.

New modular props and the stone tile share **4 world units per native pixel**.
Canvas dimensions vary with physical proportions; do not enlarge a small asset
or squeeze a tall prop to meet a uniform canvas size. Preserve aspect, measured
alpha bounds, explicit ground pivots, transparent gutters, nearest sampling and
no mipmaps. Generated originals, prompts, earlier source corrections and the
production manifest live under `ArtSource/Lobby`. Existing character animation
and the eight-frame approved Campfire are reused. The world fire has a measured
40-pixel/160-unit derivative at the shared density; its 64-pixel UI atlas remains
unchanged. Native floor ornament, stepped
water currents and sparse pixel sparks/smoke are authored shader/geometry work.
Lighting materials are independent lobby assets retaining the current bounded
scenery-light receiver; expedition art and materials are unchanged.

Lobby interaction uses one unframed bottom-center key/action row, hidden while
menus are open. Remove the permanent movement/inventory/talent/options footer
and unfocused directional instruction. Preserve useful Forge pending-choice
feedback. The Campfire approach sits below the gathering; the current character
appears as the walking player instead of a duplicate idle body. Ordinary internal menus retain the approved black/Greek frame family;
a broader redesign of those menus remains future work.

The Descent Pool opens Destinations through deliberate inner-water entry. Cancel
restores the previously selected destination and requires leaving an outer water
guard before re-entry. A separate Enter action confirms departure; it fades the
lobby for 0.45 seconds before the existing guarded run start, then reveals the
expedition over 0.3 seconds. No resource is consumed or character preview committed
by entering the water or canceling the menu. Keep Forge pending-choice protection.

The orthographic camera remains at pitch -50°, yaw -45° with existing zoom and
movement conventions. Lobby foreground parallax remains deferred. The opening
sequence remains Drugstore Studios → volcanic main menu → Play → lobby.

An optional **world-only pixel post-process prototype** supports untreated,
subtle and coarse comparisons. It is not an asset-density repair mechanism.
Untreated removes the camera blendable entirely. The one nearest-sample pass
runs after tonemapping, before full-resolution interface lettering, input glyphs
and cursor. Integer square display cells follow the horizontal viewport and
existing zoom: roughly 640 subtle or 384 coarse columns, rounded to complete
pixels. Evaluate stationary identical-world views and real movement paths before
choosing a production default. Record performance only from real hardware GPU
measurements; software-renderer captures cannot establish GPU cost. A low-resolution
world render with crisp upscale is a separate future option, not implied by this
post-process pass. Actual stationary and movement review selected Untreated as
the production default: an additional grid obscures fine character and ornament
details. Keep Subtle and Coarse available for reversible development comparison.

This addition extends the approved coarse pixel presentation. It does not claim
completion of the historical illustrated, dimensional Spirit Wings overhaul.
Runtime review results and acceptance limitations are recorded separately in
`Docs/LobbyOverhaul.md`.

## New opening sequence and volcanic title menu — October 8, 2026

This is a new addition before the existing lobby: Drugstore Studios fades in,
the new title menu appears, and Play rises through layered scenery before
fading into the lobby. The subsequent October 8 lobby overhaul above is a
separate authorized addition.
The supplied Death Must Die video guides composition, perceived depth and
motion only. No reference-game artwork is imported.

The menu mirrors the reference's composition, with editable title text and
borderless open text choices on the right. Original Greek-underworld lava
scenery uses obsidian foreground silhouettes, red atmospheric depth, ruined
temples, ash, embers and smoke. Independently moving transparent layers create
idle and pointer parallax; Play moves near layers downward faster than distant
layers to suggest a rising camera. This presentation does not change the world
camera or activate the previously deferred lobby foreground parallax.

Retain original generated sources and prompts under ArtSource/MainMenu. Runtime
layers share a coarse native canvas, genuine alpha, nearest sampling and no
mipmaps. Title lettering remains live and replaceable rather than painted into
the scenery. This work extends the current pixel presentation and does not
complete the historical illustrated Spirit Wings overhaul.

## Banner and menu alignment refinement

The original red laurel banner is modular at draw time. Its main painted bar
and complete side laurels remain visible; the lower center plate appears only
when a meaningful subtitle occupies it. Sample the original artwork without
repainting it or masking the empty plate with a background-colored rectangle.
Center title and subtitle text within their measured painted reading areas.
Use one primary painted banner per screen. Inside an already titled menu,
secondary headings such as Audio & View and Playtest Data use plain text.

Campfire names and weapon/level subtitles share the center of the character
detail panel. World interaction keys use a plain gold glyph beside the action,
without a separate key frame. Expedition prompts keep the ornate outer frame
and HUD clearance. The October 8 lobby revision supersedes that frame only in
the lobby.
Upgrade rows use even interior margins and measured font heights for descriptions,
rank controls and costs, including enlarged text and ultrawide presentation.

## Complete menu rework — October 7, 2026

The approved menu direction uses opaque black reading surfaces and the original
Power/talent selection art as the shared Greek frame family. The former baked
gray `StonePanel`/`Button` interiors and thin generic borders are superseded.
Horizontal buttons and wide panels use measured corner and repeating meander
samples from `BlessingNeutral`; never stretch the complete tall card to make a
horizontal panel. Keep the original tall Power cards, overhanging diamond,
painted laurels, aligned header and rarity treatments intact.

Character selection uses a campfire gathering: real independent idle clips,
fixed foot anchors, a living fire, a preview and a separate selection action.
The campfire is original eight-frame bonfire art in `ArtSource/CampfireUI`, with
crossed logs, a low stone ring, changing flames and sparks, preserved alpha and
a 64-pixel native frame grid at eight frames per second. The reused sanctuary
torch/brazier was rejected. Retain its generated original, prompt and measured
sampling manifest. A restrained flickering amber field surrounds the fire;
localized sprite shading catches nearby faces and characters turn toward it.
Arrange the roster from available character definitions and page larger rosters.
All four existing heroes remain available. Future definitions may opt out of
the campfire without changing historical saved identities.

Results follow the supplied Death Must Die composition: framed title and time,
compact summary/damage table, narrow Power rail, diamond build gallery, selected
details and an integrated Continue action. All values come from the detached
finished run summary. Quests, Equipment, Forge, Salvage, Dealer, Settings,
Difficulty, blessing charges, build inspection and offerings share this black
and ornate frame system and a clearer selection/details/action hierarchy.
Reference-game screenshots guide composition only; their artwork is not imported.
This menu work remains the current pixel presentation and does not complete the
planned illustrated, dimensional Spirit Wings overhaul.

## Unified selection and non-summon effects polish — October 7, 2026

The original ornate UI artwork is the approved baseline. The October 7 flat
rectangular selection frames were rejected and must not become the shared style.
Talents, Power acquisition, ordinary upgrades and Evolution choices share the
existing painted Greek frames, complete `BlessingNeutral`/`BlessingHover` cards,
diamond icons, laurel header and original Button/StonePanel settings, including
hover, press, focus, disabled and selected treatments. Preserve semantic
rank/cost/effect details and the original card aspect and overhanging diamond.
Full-screen menu scenery uses aspect-preserving cover like the talent backdrop;
the safe content canvas is separate from background placement. Avoid broad gray
washes over already subdued artwork. Readability comes from local reading
surfaces and deliberate typography. Original choice paintings contain black
backing; their modal uses matching black so the full silhouette is preserved.
Original reference-game art is not imported.

The new adult-drapery talent backdrop keeps its original Greek temple composition,
faces, lighting and quiet center, with fuller adult bust/hip silhouettes and more
revealing opaque Greek cloth. Sources and prompts remain archived. Its native
grid remains 480×300, enlarged crisply to the existing 1440×900 presentation;
this does not raise equipment, Power icon or combat sprite detail budgets.

Destination previews are captured from each actual production map, with the HUD,
player and combat actors hidden. Each of the three Greek portal pictures depicts
a different chapter and is individually clickable. Never divide one map panorama
into three apparent choices. Additional chapters occupy further pages of three;
selection, keyboard cycling and locked prerequisites remain clear. There are no
loadout statistics or character portraits.
Retain the original capture and a coarse, nearest-sampled production derivative.

The original cursor uses small ivory/bronze clusters, a crisp dark outline,
consistent hotspot, contextual hover and a held grasp. Cursor/audio behavior
uses real hit regions rather than decorative backgrounds.
Choice cards and their painted heading share the same horizontal center; preserve
the right-hand action column instead of centering the banner independently.

Road of Phlegethon uses a low connected molten river with dark cooled edges,
moving molten centers and distinct traveling surges. No repeated upright Phoenix
body per damage pulse. All other non-summon effects receive the same readability
review, including temporary birds/guardians/phoenixes and Funeral Rites. Maintain
true alpha, native budgets, phase-correct impacts, preserved damage and clear
hostile warnings. Reduced optional effects must retain essential attack cues.
The original code-native `M_MoltenRiver`, `M_PowerThread` and `M_PowerContour`
materials live under `/Game/Art/SpellEffects`; their complete source is in
`Scripts/import_power_presentation.py`. The river samples six-world-unit cells,
up to 64 live capsules on one union surface, with 130-unit-per-second currents
and a 9 Hz visual clock. Threads use a 64-by-8 grid and contours a 64-by-64 grid.
Existing Evolution form sources, crops and their 48-pixel grids remain intact.
Stone Ward keeps its six orbiting monoliths at readable display sizes; repeated
contact fragments coalesce into grounded fracture contours. Coincident Lightning
links and compact electrical impacts share bounded visual representatives.
These display limits never discard targets, contacts or earned damage.
This is the current pixel presentation, not completion of the historical full
illustrated overhaul.

## Divine Spark eligibility shield — October 7, 2026

Unavailable Divine Sparks use a yellow/gold variant of the existing coarse
player Rime Ward bubble. `M_DivineSparkBubble` keeps the exact 48-by-56 stepped
shell geometry and changes only its palette; the player's blue material stays
unchanged. The whole vessel must be visibly enclosed at normal zoom. Keep the
Chalice readable within the shield; the small objective shell bypasses depth
testing so the fixed orthographic scene cannot erase it. Preserve its
yellow offscreen outline, and use a short downward collapse when the guardians
and Evolution eligibility requirements are met. This is a small reuse of the
current pixel presentation, not new high-resolution art or the illustrated
overhaul. Collecting an available Spark opens the existing Evolution cards;
their required choice supports mouse, keyboard and controller input.

## Fractional Evolution damage and the attacking Idol — October 6, 2026

Preserve the existing Evolution silhouettes, native pixel budgets, articulated
poses, targeting and independently timed visual attacks during the fractional
damage pass. Damage now inherits a fraction of the matching parent component;
the former shared Evolution budgets and Static Field repeat-hit decay are
superseded. Real contact identities and ordinary upgrade behavior remain.

The white Mourning Idol is now a pursuing area attacker. Reuse its existing
walking, warning, release and recovery poses. Its stationary one-second warning
is a clean 420-unit circle with a hostile warm outline, restrained fill and
progress fill; the real blast flashes at release. Its visible impact lasts
0.3 seconds and must never resemble the removed harmless green blessing.
Constructs retain their separate stationary appearances. This remains the
current pixel presentation, not the planned illustrated overhaul.

## Causeway architecture refinement — October 1, 2026

The Causeway must read as an elevated masonry bridge, with continuous raised
parapets, capstones, corner returns, a substantial deck underside, connected
piers and open arches. Derive its exterior from the complete floor union minus
real gaps before clipping streamed chunks; internal court joins are not walls.
Keep every decorative wall outboard of the unchanged traversable boundary.
The fixed camera's foreground walls use lower coping to preserve combat visibility.

Use the original `ArtSource/MourningCauseway/Environment/CausewayStone.png`
and retained generation prompt for quiet worn limestone. Its larger source is
sampled on a strict 64-by-64 nearest grid per tile, without mipmaps. The same
coarse masonry texture wraps real wall faces with distinct directional values.
Do not restore the busy repeating gold floor grid. Earlier maps retain their
own ground and water materials.

The river is several hundred units below the walkway. Slow, coarse jade currents,
broken mist veils, descending piers and distant Greek ruins establish depth.
Keep the background dimmer than the deck and combat cues. Logical-space material
coordinates must survive rebasing without sliding the texture across its geometry.
Architecture uses streamed instanced meshes, with no decorative collision or
per-frame reconstruction. This remains the existing pixel-art presentation,
not the planned illustrated overhaul.

Validate both rails, actual broken edges, courts, former ends, distant
continuations and streamed joins at the normal camera. Include damaged enemies and warnings against foreground walls;
empty middle-of-deck screenshots do not establish visual acceptance. Chapter III
overhead bars and ground shadows must resolve the visible Causeway body instead
of consulting its hidden legacy sprite.

## Mourning Causeway — October 1, 2026

Chapter III uses the existing fixed camera and pixel scale. Its new production
sources live in `ArtSource/MourningCauseway`; keep each original PNG and its
generation prompt. Runtime imports use nearest sampling, no mipmaps, true alpha,
and measured per-pose bounds on one fixed canvas per sheet. Ordinary enemies use
a 48-pixel longest canvas axis, champions 64, Aeacus 80, and world props 64.
The pickup's Chalice silhouette must remain readable at small marker size with
the same yellow edge treatment as Power Scrolls. A larger generated source is
not permission to display finer detail than those native budgets.

Use gray marble, aged bronze, dark teal cloth and restrained spectral green to
distinguish the bridge from the desert. Reuse suitable established Greek paving,
parapets and columns. Keep all three core movement lanes clear. The depths are
visibly below the deck; collision follows the actual broken edges.

Animation requires articulated idle, movement, warning, release, recovery and
death poses. Keep foot anchors, body scale, facing and lighting consistent.
Neighboring frames must not leak into the visible crop. The Causeway material
may mask measured, disjoint foreign fragments only when alpha validation proves
zero pixels belonging to the current pose are removed. Never clip limbs to hide
a bad sheet. Leave the existing Dunes material unchanged.
Measured fixed canvases may legitimately extend beyond an atlas edge. Preserve
their full UV origin and size in the Causeway material; clamping that padding
shifts the body between poses. The measured frame mask supplies transparent
padding. Verify the actual material transform and ground pivot, not only the
metadata rectangle.

Validate production sprites beside a playable hero at the normal camera, in
both 1600×900 and 1920×1080 captures. Inspect warnings and releases as well as
idle art. Ground telegraphs remain clean outline/fill/cast-fill shapes, and
processions have no whole-formation ground decal. Measurements support visual
review; they do not replace it. This addition does not implement the planned
illustrated art overhaul described later in this guide.

The normal-zoom review required preserving species colors through the release
pose, restrained neutral exposure for the darkest bodies, and art-only standing
heights of 126 for the Colossus, 144 for the Titan and 190 for Aeacus. These are
presentation dimensions, not permission to enlarge collision or pixel budgets.
Causeway warning materials are separate assets: active support/tether fields
use a 9% fill, hostile fields 16%, and clear 86% borders. Harmless fields do not
flash as damaging impacts. Do not overwrite the earlier maps' material parents.

## Unleashed Evolution readability — September 30, 2026

The 0.24.0 pass reuses the approved 18 Evolution forms and established power
atlases. Greater spectacle comes from real independently damaging attacks:
targeted landings, outward bird flights, moving chains, pillar follow-ups,
companion charges, separate arrows and returning crescents. Preserve the
48-pixel canvas limit and the documented padded 32-pixel-body exceptions below.
Increasing world-space size must not increase texture resolution or blur sampling.

Keep each projectile, landing and chain visibly tied to its live attack path.
Moon Scythes retain authored flat saw-blade rotation while following separate
targets; target seeking is movement, not a replacement animation. Animated
summon silhouettes and anchored poses remain the reference for companion art.
Every visible attacking piece must have its own appropriate contact or phase.
The October 1 balance pass allows explicitly authored shared cast damage for
Sacred Ground's Evolutions and finite wave/discharge budgets for Thunderbolt.
Each piece still lands its own attack; multiplying pictures must not multiply
the full parent damage unintentionally. Thornlash's crossing paths share one
contact per enemy per strike, with separate later bites or contraction phases.
Blood Nova crowns and spear waves, and Frost Nova's lances/fronts and crystal
eruptions, likewise define separate contact phases instead of multiplying damage
where pieces overlap. Static Field's transformed pulses grow weaker against
the same victim within one storm, but every pulse still deals damage.
Keep these rules clear in descriptions and preserve the visible transformations.

Review all 58 branches at the normal camera width, against moving crowds and
lone bosses, with full and reduced optional effects. Inspect silhouette,
occupied pixel scale, pose pivots, clipping, alpha, travel, impact and whether
friendly effects hide hostile warnings. Preserve clean filled/outlined warning
geometry. Record actual capture coverage and unresolved defects in the versioned
validation report; numerical tests alone are not visual acceptance.

## Power delivery retrofit — September 30, 2026

The 0.22.0 pass reuses the approved power atlases and their existing pixel
sampling. Actual travel, growth, timed impacts and withering follow gameplay
clocks; a moving sprite alone does not justify changing hit timing. Preserve
Moon Scythe's authored flat rotation and the existing vine endpoint artwork.
Tidal Wave uses independently animated crest pieces along its real advancing
footprint. The Bloom seed stays opaque, while the mature planted artwork uses
45% effect opacity so enemies remain readable through its fronds. Its clean
ground boundary still shows the growing damage area. Enemy warning visibility
must take precedence over a large friendly effect. This is a reuse and motion
pass, not completion of the planned illustrated overhaul described below.

## Late Dunes ordinary variants — September 27, 2026

The Armored Vanguard reuses the Spear Commander animation sheet; the Veteran
Spellcaster reuses Oracle Lamia. Their ordinary Dune Hoplite / Ember Lamia body
sizes and collision remain unchanged. Override the reused champion sheets to
the ordinary **48-pixel longest canvas axis**, preserving measured pivots,
frame masks, lighting and grounded shadows. Their armor/staff silhouettes
distinguish them from the ordinary roster without a new high-resolution source.
Keep actual authored thrust and casting poses, clean lane/volley warnings and
the existing immediate contact behavior. Review both variants beside ordinary
enemies and the player at normal zoom, plus crowded casts with effects reduced.
Sources and existing champion presentations remain unchanged.

## Clean warnings and immediate contact — September 27, 2026

Ground ability indicators on both expeditions use only the exact outer boundary,
a restrained interior and a cast-progress fill. Remove internal arrows, lines,
chevrons, spokes, grids, runes and decorative motifs. Direction comes from the
actual cone or lane silhouette. Preserve safe gaps, terrain cover and the captured
damage footprint. The progress fill reaches completion at the real release;
active fills and impact flashes follow actual damage windows. Essential warnings
remain readable with optional effects disabled. This supersedes the decorative
attack motifs in the 0.21.1 presentation below.

Contact melee hits immediately when eligible. Show the strike pose at contact,
without a ground anticipation decal. A contact response during another ability
must preserve that ability's main pose, cast clock and warning. Reuse the existing
coarse attack art and preserve animation-only Closing Ring and Shield Pincer cues.

## Ashen Dunes Shield Pincer — September 27, 2026

Shield Pincers reuse the animated desert shield guards without new artwork,
camera changes or sampling changes. Two screen-horizontal walls, four ranks
per side, enter from above and below. Start every visible sprite fully outside
the gameplay viewport; their approach is the warning. Keep ranks visibly
separate and shoulder to shoulder, with small terrain bends and permanent
casualty openings. Do not apply Closing Ring circular geometry to this role,
and do not add arrival or melee ground decals beneath intact pincer members.
Review both approaches at normal zoom plus a diagnostic full-formation overview.

## Ashen Dunes authored motion — September 27, 2026

The animation pass uses separate drawn frames for the five ordinary desert
enemies, four champions and Talos. `ArtSource/AshenDunes/Animation/` retains the
unchanged transparent sheets, full generation prompts and measured frame regions.
Ordinary and champion sheets contain 16 poses; Talos contains 24, including
distinct stomp, beam, column and furnace-ring gestures and exposed-core recovery.
This supersedes the original Dunes single-pose lean/squash and four-pose Talos.

Keep a fixed camera-facing plane and stable measured foot pivots. Articulate
limbs, weapons, tails and cloth in authored frames; do not count rotation,
stretching or tint pulses as character animation. Sampling remains 48 pixels
on the longest ordinary-enemy canvas axis, 64 for champions and 80 for Talos.
Keep a shared canvas scale throughout each sheet, grounded shadows, true alpha,
nearest filtering and no mipmaps. Per-frame measured alpha bounds exclude
neighboring poses from a wider fixed canvas; preserve the source PNG unchanged.
Shield guards in desert Closing Rings use the same Dune Hoplite design with
authored movement and melee poses, retaining their separate shield overlay and
off-screen arrival behavior.

All enemies on both maps must visibly attack at close range. Existing Shores
melee sequences are reused; the Spirit, Archer and Oracle receive separate
four-pose palm swipe, bow shove and staff jab sheets in
`ArtSource/AshenDunes/ContactMelee/`. Show these only during close attacks and
restore the original ranged, movement and death animation afterward. Use the
same 48-pixel budget, lighting, measured pivots and frame masks.

Dunes warnings use crisp boundaries, restrained interiors and a cast-progress
fill. Join successive projectile segments and ring chords into one visible
shape, retaining the exact captured geometry and safe breaks. Projectile paths
show the player-center collision envelope (bolt radius plus player radius), stop
at terrain cover and clear on release. Ground attacks flash at their real damage
event. Essential warnings remain visible with optional effects disabled. Falling
columns use several aspect-correct pieces inside each full damage lane; they
never introduce invisible collision or change the attack's timing.

Acceptance requires actual game-rendered motion at normal zoom: every enemy,
every champion attack, all Talos patterns, crowded overlap, reduced effects,
pause, cancellation and rebasing. Static sheets and compilation alone are not
visual approval. Record the completed review and limitations in
`Docs/Validation-DunesMotion-0.21.1.md`.

## Ashen Dunes expedition — September 27, 2026

The second expedition uses the same coarse pixel presentation and fixed camera
as Shores, with muted ochre sand, weathered Greek sandstone and bronze. Preserve
the distinction between these implemented sprites and the historical illustrated
overhaul below. Do not introduce Egyptian symbols or a higher-resolution art style.

`ArtSource/AshenDunes/` retains unchanged source sheets and their full prompts.
`RogueDunesArt.h` supplies measured crops and foot anchors; the giant scorpion
crosses its source sheet's nominal cell boundary, so equal-cell slicing is invalid.
Production material sampling caps ordinary monsters at a 48-pixel longest axis,
elites and scenery at 64, and Talos at 80, with the other dimension fitted to the
source aspect. Nearest import alone is insufficient. Ground sampling is 64 pixels
per repeated tile. Talos uses four distinct articulated poses with a shared foot
line. Compare all of these against the existing player at normal gameplay zoom.

Use true alpha, coarse stepped silhouettes, local lighting receivers and grounded
shadows. Essential attack warnings remain legible over the muted ground when
optional combat effects are disabled. Captured footprints must match the actual
damage and pillar cover; falling-column art must not invent an invisible blocker.

## Refinement presentation — September 25, 2026

The Ambrosial Spring's off-screen marker uses the same crisp yellow silhouette
stroke as Power Scrolls. Keep the Spring's original RGB, aspect ratio and 64px
sampling; the outline follows existing marker opacity and edge motion.

Uncollected equipment has a narrow, upright rarity-colored pixel beam anchored
to its ground position. Reuse the established rarity palette; keep gear small
and beams restrained, with no screen-filling halos. XP, coins, hearts and scrolls
retain their own pickup visuals. A beam belongs to its pickup and disappears
on collection, unloading/removal or reuse; streaming restores the matching beam.

Pestilent Bloom retains the approved purple flowers and green decaying growth.
Animate individual fronds and petals on the coarse 80px material sampling grid,
with sparse rising square spores, emergence and fade. Keep the ground anchor
and actual damage footprint fixed; this is material motion, not sprite rotation.

Fault Line retains `FaultLine-v2.png` and its branching stone rim. Animate a
restrained orange/yellow molten flow inside the dark cleft, sampled at 128×40
across the measured crop. Reveal along the original long axis without shearing
or transverse stretching. Its damage remains Earth; the molten appearance
does not imply Burning. Both spell animations use paused gameplay clocks.

The Minotaur's Fissure Lanes distinguish warning, the real damaging pulse and
the active interval. Essential captured ground footprints and the safe middle
gap remain clear with optional combat effects disabled. A pulse flash aligns
with the actual damage event; it never serves as a decorative false impact.

## Closing Ring geometry and approach — September 24, 2026

Each Closing Ring encounter forms two concentric circles of existing shield
skeleton artwork on the ground plane. The camera naturally projects circles
as ellipses. Never derive the formation shape from the rectangular screen
edge or an arbitrary terrain outline. Keep both ranks visibly separated,
with only small local adjustments around scenery. Review an arrival overview,
the approaching formation, and normal gameplay scale before accepting changes.
Gameplay camera angle, sprite resolution and shield artwork stay unchanged.

The 0.19.5 direction supersedes 0.19.4's close, warned arrival. Both complete
ranks must begin fully outside the actual gameplay viewport, including their
full elevated sprites, at the current zoom and aspect ratio. Pack intact
neighbors shoulder to shoulder with separated bodies and no passable gaps.
During movement, allow small local bends around scenery while retaining two
distinct circular ranks. A wider local separation is acceptable only when
solid scenery itself seals that opening; the wall must remain impassable until
the player earns a breach. Relax spacing back toward the tight rank as the
obstacle clears. The circular formation advances through ordinary movement; its
approach supplies the warning. Do not use arrival decals, ground bands,
indicators or translucent materialization, and never substitute a close spawn.
Reuse the existing shield art without changing the gameplay camera.

Accept an approach only when both ranks can reach a stationary player's normal
view on safe ground. If no complete offscreen route fits, keep that event
pending rather than teleporting it beside the player. Review initial full-sprite
exclusion, the approaching formation and normal gameplay scale at multiple
aspect ratios, with stationary and moving players. An overview alone does not
establish visible delivery. Broken shield slots remain open as survivors move.
Placement may prepare a candidate ahead of observed player movement, but visual
acceptance always uses the player's actual position and viewport when the
formation appears. Prediction never permits a visible initial sprite.

## Undertow presentation — September 18, 2026

Keep Undertow's existing Poseidon artwork and expanding ground spiral. The
ground footprint carries the affected radius; upright foam must not inherit
the full pulse diameter. Use three separate, aspect-correct foam accents,
capped at 160 world units, moving outward from 0.3 to 0.8 of the visual radius.
Keep their opacity at 0.4 or below. Review early, middle and late frames at
normal gameplay zoom: the foam must not become a screen-high column over the
caster. This changes presentation only, not the pulse's combat radius.

## Enemy spellcaster bolts — September 18, 2026

Ordinary and elite enemy spellcasters use a compact warm ember bolt with a
rounded ivory core, stepped orange edges and short burgundy wisps. The original
four-pose sheet and full built-in generation prompt live in
`ArtSource/CasterProjectile/`. Enforce a 32×16 effective grid for each measured
frame, retain true alpha, and keep the luminous core centered on the projectile's
actual collision position. The trail points opposite projected travel; animation
must not wobble the core or change the hitbox. Keep the existing purple player
staff bolts, enemy arrows and Warden soul artwork distinct. Review the new bolt
at normal gameplay size and all travel directions before accepting it.

The 0.19.1 implementation passed a packaged gameplay-size review at 1600×900
and 1920×1080: eight headings, four animation poses beside the existing staff
bolt, and both ordinary and elder caster firing paths. The complete source,
measured crops and validation notes remain in `ArtSource/CasterProjectile/`.

## Required pixel-art acceptance rules — September 17, 2026

The user again rejected equipment artwork that was too finely detailed. These
rules take precedence over historical illustrated studies and over a generator's
claim that an image is "pixel art." A large source sheet with pixel-like edges
is not evidence that the finished art matches the game.

- **Equipment and power icons have a 32×32 effective pixel budget per icon.**
  Use deliberate, clearly visible square clusters, stepped silhouettes, broad
  shadow/highlight shapes and a small material palette. Simplify tiny skulls,
  fur, engravings and metal textures instead of retaining painted micro-detail.
  A larger source PNG may be preserved, but the production presentation must
  actually enforce this budget. Merely importing it with nearest filtering is
  insufficient. Do not use a full-screen pixelation filter as a substitute.
- Compare new icons against the existing padded Host helms and Mastery power
  icons **at identical displayed sizes**, with the approved coarse Keiana image
  as the overall pixel-density reference. Older detailed equipment source
  sheets are historical material, not permission to reintroduce finer art.
- Keep every complete silhouette inside its own measured source region: spear
  tips, sword hilts, bow strings, hood wisps, shoulders and fingers must not be
  cut by a crop or borrow pixels from neighboring artwork. Do not assume an
  equal atlas grid matches the painted bounds. Keep at least 12% clear display
  padding per side, normally 12–15%, using a measured crop and centered fit.
  Preserve aspect ratio. Square and diamond frames require separate fitted
  bounds; do not stretch an icon to fill a frame or hide clipping under it.
- Use real transparent alpha, clean dark edges, restrained colors and no matte,
  fake checkerboard, diffuse glow or stray fringe. Preserve original generated
  sources and full prompts. Retain crisp nearest sampling, no texture mipmaps,
  and consistent effective pixel size across related assets.
- Apply the coarse treatment to **every presentation of the new item**:
  collection, equipment, tooltip, forge, dealer, salvage and ground drop.
  A shader-loading fallback must not silently display the high-detail source.
  Smaller ground gear must retain readable rarity cues without oversized halos.
- World props use a documented native-detail budget suited to their displayed
  size (64×64 for the Ambrosial Spring), grounded pivots and the approved
  pitch −50°, yaw −45° projection. Large render dimensions never justify more
  painted detail. Camera-angle wording alone does not prove correct geometry.
  Match the scenery's lighting response and ground shadows; a prop should not
  remain uniformly bright while nearby stone responds to the local light.

For the Scarcity items, `RogueScarcityItemArt.h` defines sixteen measured,
non-overlapping square crops on the unchanged `EquipmentIcons-Pixel.png`.
Both UI and ground presentations use 32×32 sample centers, a **0.76 centered
fit**, and rejection of source alpha **at or below 0.08**. This leaves at least
12% clear display padding while preserving aspect ratio. The old equal-cell,
0.88-fit treatment is superseded: it cut the upper edge of two bottom-row
silhouettes. The alpha cutoff is a material operation, not a source repaint.
`ArtSource/Scarcity/ArtMeasurements.json` records the original finding and the
replacement crops, source hash, padding and sample bounds.

The Spring uses its measured 724×790 source region, aspect-correct 150-unit
world height, 64×64 sampling and fit 1. Its material opts into the same scenery
lighting receiver as surrounding props and retains the shared silhouette ground
shadow. Menu and off-screen Spring icons also enforce 64×64 sampling through
`/Game/Art/Scarcity/M_UISpringPixel64`. The `SpringIcon` helper fits the same
724:790 aspect ratio inside each UI rectangle; it never stretches the Spring
square or falls back to its full-resolution source. The UI material rejects
alpha at or below 0.08 and uses the established Canvas color transfer. Original
PNGs and full generation prompts remain untouched. These settings are production
requirements, not a substitute for visual acceptance.

**Required review before reporting artwork complete:** inspect a side-by-side
game-rendered comparison with approved existing icons at the same size; inspect
all new icons at their actual small UI size and on the ground at both 1600×900
and 1920×1080. Check clipped edges, neighboring-cell bleed, alpha fringes,
readability and apparent pixel density. Record the source, effective grid,
display sizes and capture paths in the milestone document. Regenerate or
simplify art that fails. Source generation, import success and automated bounds
tests alone do not count as visual approval; report any review still pending.

The Scarcity production revision passed this review in the Shipping package at
1600×900 and 1920×1080: twelve captured scenes at each resolution, with all
sixteen items checked at 32/48/64 logical UI sizes and on the ground. The Spring
was also reviewed in its world, marker and menu presentations. Each packaged
review passed 105 automated assertions; all 24 captures were visually inspected.
See `Docs/ScarcityMilestone.md` for capture paths, comparisons and limitations.
This acceptance applies to the reviewed revision, not future generated assets.

## Power Scroll marker outline — September 17, 2026

Off-screen Power Scroll icons have a thin, crisp yellow stroke following the
scroll silhouette. Both exploration and smaller combat markers use the stroke;
it fades with the existing icon. Preserve the original scroll colors, size,
direction arrows and smooth edge motion. The source artwork and world pickup
remain unchanged; a dedicated Canvas material adds the outline at runtime.

## Stone Ward, vines and equipment polish — September 17, 2026

The user deliberately makes **Stone Ward clockwise as seen on screen**, at a
112.5-degree/second baseline. This is the sole exception to the counterclockwise
convention below; Moon Scythe, enemies and other effects keep their directions.

Thornlash art must connect its real source to its real target. Primary roots
follow the player; branches begin at their struck enemy and end at the next
target. Authored root/tip anchors, projected segment lengths and camera-depth
clearance preserve alignment when facing down and while either actor moves.
The original vine artwork and approved camera are retained.

Original replacement head-item and basic-projectile sheets are preserved in
`ArtSource/Host/`, with their full built-in generation prompts. Helm identities
remain Corinthian Helm, Oracle's Hood, Laurel Circlet and Wolfguard Helm. Their
dedicated padded atlas uses the shared 32px icon sampler and an 82% square fit.
Basic arrows, throwing spears and staff bolts use measured horizontal regions,
coarse sampling, true alpha and projected travel direction. These changes
preserve weapon physics and established art outside this scope. Runtime review
and limits are recorded in `HostMilestone.md`.

## Forge salvage and marker motion — September 16, 2026

Reforge and Salvage share the existing illustrated forge backdrop, bronze
frames and coarse pixel inventory art. The forge panel no longer displays a
character portrait or selector. A small native 16×16 bronze hammer glyph marks
the salvage action and follows the pointer while armed. High-rarity confirmation
uses an opaque dark reading surface, with the exact item icon and rarity color.

Power Scroll markers retain their existing artwork and relative sizes. Their
positions now follow one continuous rounded edge path with quick smoothing,
stable local separation and a short fade when the pickup enters view. Smooth
local lanes keep the timer, Life, dodge and run-level values readable. Decorative
HUD frames may overlap the marker lane; avoid jumps to distant empty HUD slots.
The camera and world scroll art remain unchanged. Validation and the playable
package are recorded in `ForgeSalvageMilestone.md`.

## Power Scroll collectible — September 16, 2026

The six power-acquisition rewards share one original coarse pixel scroll: ivory
parchment, bronze rollers, a plum seal and a small lilac star. The full unchanged
source and generation prompt are preserved in `ArtSource/PowerScroll/`. Runtime
sampling uses a padded crop of that source for both the world pickup and its
directional edge marker. Exploration markers are larger than dropped-scroll
markers. Hide markers when their destination is on-screen or a menu is open,
and remove them when the reward is consumed. Keep the existing camera and
counterclockwise movement convention unchanged. Rendered validation is recorded
in `Docs/PowerScrollMilestone.md`.

## Moon Scythe movement — September 16, 2026

The user's attached silver/lilac crescent is preserved unchanged as `ArtSource/SpellEffects/MoonScythe.png`. It launches outward while its energy arc sweeps counterclockwise like a flat saw blade. The user explicitly rejected both rotating the camera-facing picture and rotating that same flattened picture on a horizontal quad. Their final instruction is **“stay flat, not spin the same image”**, with a sprite-sheet reference showing the arc changing between frames.

Use the original eight drawn poses in `MoonScythe-Animation.png` on a **fixed** visual plane. The opening and luminous arc advance around one consistently horizontal oval; the underlying sprite must not rotate, tilt, tumble, or turn edge-on. This is a frame-by-frame effect with perspective baked into its art, so a fixed camera-facing display preserves that already drawn perspective. Measured row crops keep the pivot steady. The world projectile still moves outward and uses its actual traveling collision. This supersedes both rejected rotation previews and keeps the counterclockwise convention. The user approved the drawn-frame approach with “Exactly”; final runtime review remains separate. See `Docs/SpellMotionMilestone.md` for verification status.

## Ember Fan animation — September 16, 2026

The user requested animation of the approved Ember Fan concept. The dedicated six-frame `ArtSource/SpellEffects/EmberFan-Animation.png` preserves its yellow-white core, orange tongues and dark-red pixel edges. A cast plays ignition, flare, flowing flame silhouettes, breakup and embers once over the existing 0.42-second lifetime. Measured row regions keep the casting tip fixed; movement and aim after casting must not move the effect. Project onto the existing world ground plane through the approved camera, preserve true alpha, and remove diffuse matte halos. Damage, range and cooldown remain unchanged. Original sources and both built-in generation prompts are preserved beside the atlas. Runtime checks and preview are recorded in `Docs/EmberAnimation.md`.

## Current production direction: strongly pixelated artwork

### Crossroads menu and prop expansion — September 13, 2026

The user rejected the first Crossroads world-prop paintings because their
shallow bases did not match the approved 50-degree scene. The camera remains
pitch -50, yaw -45. Repaint and measure the prop geometry: horizontal world
edges project at approximately +/-37.45 degrees (rise/run sin(50) = .766),
with upright verticals. A camera-angle phrase in a generation prompt is not
proof of alignment. Preserve the rejected source as `WorldAtlas-Revision01.png`
and its gameplay reference. The replacement must also receive the same local
lighting as the surrounding environment. Review the pedestal, dealer and tree
in the actual scene before tester packaging.

The approved expansion replaces flat gray menu interiors with continuous
illustrated scenes, while retaining quiet translucent reading surfaces. Eight
original scenes in `ArtSource/Crossroads/MenuAtlas.png` give trials, forge,
rituals, the Styx, heroes, quests, fruit and the dealer distinct settings in one
coarse pixel family. `WorldAtlas.png` supplies the quest pedestal, fruit tree and
dealer. The import preserves both source images; runtime sampling selects a
320x200 scene grid and 96x96 prop grid. The existing talent-tree illustration and
node layout remain the reference for composition and remain unchanged.
See `CrossroadsMilestone.md` for implementation scope and validation status.

### Rotation convention — September 13, 2026

Except for the explicitly requested clockwise Stone Ward above, intentional spinning and orbiting motion must run **counterclockwise as seen
on screen**, including enemy approach spirals, rotating projectile patterns,
orbiting summons, and directional aura/effect rotation. Future additions must
follow the same direction; do not randomly alternate clockwise variants.
Use `RogueRotation.h` for procedural motion: decreasing world-XY angles and
decreasing billboard-local angles appear counterclockwise in the approved view.
Static layouts, aimed headings, shortest-path turning toward a target, wingbeats,
and other back-and-forth animation are not continuous spins. Keep the camera
unchanged. Any new baked vortex animation must have its frame sequence checked
at gameplay scale so its apparent motion agrees with this convention.

The user corrected the character-progression menu to one unified, compact tree,
closely following the composition of the Death Must Die reference preserved at
`ArtSource/ArtDirection/TalentTree-Reference.png`. Do not present three separated
branches or put character cutouts beside a plain panel. Use a narrow five-column
tree, a compact centered title, character selector and available/earned counter,
and one continuous illustrated background. Original adult Greek goddesses are
integrated into a dark temple frame, with subdued scenery visible behind the
nodes. Back and the paid reset remain compact. The reference is not imported as
production art.

`ArtSource/AscensionMenus/AscensionTreeScene.png` is the original production
background, prepared at 480x300 native resolution and enlarged crisply to
1440x900. Source art and the full built-in image-generation prompt are preserved
beside it. The earlier separate goddess cutouts remain archived. Matching shrine,
audio, reroll, banish and lock emblems use true alpha and 64x64 native canvases.
Existing talent icons keep their original character and stable art-cell index
when the live catalog is consolidated. Keep rank badges and paths readable over
the illustration, with high-contrast decoration outside the central tree.

The subsequent talent-frame revision removes routed connector rails, horizontal
elbows, tiny chevrons and plus marks. Each character has its own fixed irregular
arrangement of empty cells. Large, filled, pixel-stepped arrows occupy those
gaps and point down to the dependent talent. They represent deliberate thematic
prerequisites, not arbitrary routing or a randomized layout on each visit.
Node borders use restrained beveled stone and bronze with stepped corners,
readable rank plaques and subtle state highlights close to the reference's
small framed icons. Preserve the full illustrated background and existing icons.

The latest approved follow-up direction is a complete, visibly pixelated art
overhaul across environments, characters, enemies, summons, effects and interface
artwork. After approving the coarse Keiana reference, the user explicitly
authorized applying it to the entire game. The new artwork is now imported across
77 production textures, 29 animation profiles and seven re-authored materials;
the existing pixel cast-warning material is retained. Track the exact coverage,
validation and authoring workflow in `Docs/PixelArtOverhaul.md`. Historical
illustrated studies remain preserved and are separate from the production set.

### Approved pixel-density reference — Keiana

The user selected the second, coarser Keiana test: "I like the new bottom pixel
art style." The exact approved image is preserved at
`ArtSource/ArtDirection/Keiana-Pixel-Style-Approved.png`.

Match its large, clearly visible square pixel clusters, substantially simplified
fur and facial features, broad flat shadow/highlight shapes, stepped contours,
and restrained charcoal/slate/cream palette with amber, burgundy and bronze
accents. This supersedes the first, finer Keiana pixel test as the pixel-density
reference. The intended character-detail budget is roughly a 32-pixel-tall design
enlarged crisply; the reference itself is an enlarged generated concept, not a
measured 32-pixel production sprite. Preserve natural quadruped proportions and
the straight sword gripped by its handle.

Production adoption retains the shared 50-degree projection, consistent sprite
pixel scale, clean alpha, animation grounding and gameplay-size readability.
The concept is archived as reference; newly authored production sprites follow
it rather than using the comparison image itself as game artwork.

Preserve the approved orthographic pitch -50, yaw -45, the shared projected ground
axes, dimensional composition, original Greek-underworld identity and gameplay
geometry. Establish deliberate pixel clusters, a consistent apparent pixel size,
limited material palettes, readable silhouettes and clean alpha edges. Scaling
must keep pixels crisp, while animation and camera movement remain smooth. Text
must remain legible. Test the style on a representative scene before extending
it across the game; do not rely on a full-screen pixelation filter to replace
asset work.

This authorized direction includes the cast and interface artwork, superseding the
earlier environment-only scope restriction. The implemented
environment migration and its historical approvals are documented below. Lobby
parallax remains deferred. New telegraphs should already use clear pixel-stepped
shapes compatible with the future style.

## Implemented illustrated oblique direction

Approved direction, September 12, 2026. The user selected **Spirit Wings**, the third column of the Bird Swarm concept board, and wants a future complete art overhaul toward the board's more dimensional, angled environment style. The referenced Diablo II and Death Must Die qualities are composition and perceived depth; create original Chronicles of Styx artwork.

## Current approved production scope

The follow-up cleanup defers lobby parallax to a later polish pass. Dedicated
parallax foreground layers are inactive; ordinary world scenery still fades when
it obscures the player. Preserve the retained layer assets and implementation.
The Archive, Armory, Portal, Shrine and related rectangular architectural pieces
must match the approved arch's actual projected ground axes, rather than relying
on an image-generation camera-angle label. Inspect at normal gameplay scale.
Foliage cutouts require clean edges over dark terrain without white matte fringes.
The user's final foliage correction explicitly darkens all white/pale pixels in
the affected tree and brush sprites, including interior highlights. Keep their
alpha silhouettes and leave other nature cells unchanged. Revision02 preserves
the source art, deterministic cleanup, measured results and after-only previews.
The scoped HUD cleanup adds a fitted timer backing and matching XP/objective bar
art; the objective bar belongs beneath the top-center timer.

The user subsequently authorized the complete **environment-only** migration of
the normal sanctuary and Shores of Styx, including first-level procedural
variation and lobby parallax foreground. Preserve existing player/enemy/summon
artwork, animation profiles, UI, combat, progression, and stable identities.
The earlier plan to repaint characters is superseded for this work. Camera
projection, grounding, screen-relative movement and attached effects may be
adjusted to make those existing sprites function in the approved perspective.

Use pitch **-50**, yaw **-45**, and the actual approved aligned arch. Environmental
assets share its upright verticals, diamond bases, painted stone/bronze/ivy and
upper-left lighting. The new source family is `ArtSource/Environment`: 40 measured
architecture/nature/station sprites and five ground textures. The approved
preview floor is reused as Paving; other source sheets and full prompts are
preserved. Transparent atlas packing uses the user's existing permission for
local Python sprite cleanup; no third-party reference imagery is imported.

The first level extends existing streamed chunks with RunSeed-driven compositions,
clearings, trees and ruins. Preserve site ledger/rates, rewards and encounters;
keep central/edge routes and site approaches open, and regenerate the same logical
chunk after unloading/rebasing. Failed optional placements leave open ground.
The lobby layout remains consistent. Its ordinary scenery retains player/prompt
visibility protection; its dedicated parallax foreground is currently deferred.

This migration is implemented and validated; `Docs/EnvironmentValidation.md`
records the final production audit and its limits. Historical sections below describe the preview work before
production authorization, not a restriction on the now-authorized migration.

**Approved playable visual standard:** after viewing the aligned scene, the
user explicitly said the **50-degree view** looked really good and that what
was on screen looked great. Use orthographic pitch **-50**, yaw **-45**, the
aligned painted architecture/paving, soft contact shadows and individual
Spirit Wings as the reference for the overhaul. The 60-degree preview toggle
is a comparison view. The production migration now follows that approved
standard under the environment-only scope above.

Reference: `ArtSource/ArtDirection/BirdSwarmConcepts.png`. This is generated concept art, not a screenshot, imported production sprite sheet or proof of final gameplay scale.

The user's architectural alignment reference is preserved at
`ArtSource/ArtDirection/GroundAlignmentReference.png`. It is a reference-only
game screenshot, not a production asset. Match its shared paving/building
axes and upright pillars using original art.

## Visual target

- Detailed illustrated sprites with clear silhouettes and restrained texture. Favor painted volume and deliberate edge highlights over the current flat tiled appearance.
- A consistent oblique viewpoint: diagonal paving and architecture, readable top and side faces, visible stone thickness, bevels, recesses and contact shadows. Ground should feel constructed rather than wallpapered.
- Unified light direction, material treatment and perspective across floors, walls, props, characters and effects. Depth comes from the artwork, placement, shadows and overlap as well as the camera.
- Architecture must follow the same ground grid as the paving. In the 50-degree, 45-degree-azimuth study, horizontal block edges project along roughly +37.45/-37.45 degrees, while pillar edges remain upright. Do not use a front-facing arch with shallow horizontal base/lintel edges over diagonally projected ground. The user explicitly corrected this mismatch after the first playable preview.
- Dark Greek underworld materials: weathered stone, moss, aged bronze and restrained magical accents. Strong color belongs to characters, pickups and actionable effects; ground detail supports their readability.
- Keep the existing preference for thin UI borders, proportional artwork and comfortable text margins. Do not turn this world-art direction into another heavily framed UI redesign.

## Chosen Bird Swarm direction

Use the third concept's pale jade spectral birds with readable bodies, individually defined wings and sparse drifting feather traces. Keep birds smaller in ordinary gameplay than the enlarged concept presentation.

Animate a bounded flock with staggered wingbeats, banking and small height differences. Maintain space around the player. Rank growth widens flight paths using the actual aura radius while preserving individual bird size; modest density growth can support the larger area. Use brief swoops to communicate existing damage pulses. Keep trails sparse and preserve enemy warning visibility.

Replace the current single ground-plane flock animation. Do not implement new summon AI or change damage timing, aura radius, stats or behavior as part of the visual replacement. **Spirit Wings is the chosen visual concept label; the existing power remains Bird Swarm with stable ID `BirdSwarm` unless the user requests a rename.**

## Recommended production order

1. **Establish one coherent scene.** Build an isolated art preview containing a small floor section, wall or arch, column, Keiana, an enemy and Spirit Wings. Use it to choose viewpoint, lighting, sprite scale, shadows and overlap rules before producing a whole asset library. This is an art test, not an additional live-map landmark.
2. **Preserve the approved view and readability.** The user approved the 50-degree playable view. Check future assets against its character facing, foreground occlusion, warning visibility, melee sweeps and ground effects at normal gameplay size and different zooms. Keep the same projection across new art.
3. **Refine existing environments.** Rebuild the sanctuary first, then existing level floors and scenery, using the established visual rules. New landmarks and map events remain deferred while the map's art is refined.
4. **Preserve the retained cast and interface.** Current character/enemy/summon artwork and UI remain approved for reuse. Any future repaint of those assets requires a separate user request.

## Isolated preview implementation — September 12, 2026

The first playable study is implemented behind `-RogueArtPreview`; see
`Docs/ArtPreview.md`. It includes original painted paving, a carved ivy arch,
measured Keiana/hoplite animation studies, and individual Spirit Wings birds.
The approved 50-degree camera now supports screen-relative movement and an
explicit horizontal viewport width, avoiding the inherited vertical-axis zoom
that initially made the scene appear too small. Camera comparison and zoom
are temporary preview controls. This was the isolated study that preceded the
now-authorized production environment migration.

The generated arch and bird sheets initially contained fake checkerboards.
The user explicitly approved local Python cleanup; original files, full
prompts and source hashes are preserved in `ArtSource/ArtPreview`. Character
poses are isolated into padded atlases without scaling or repainting. Use real
alpha, measured foot/body pivots, and soft translucent contact shadows for
future work in this direction.

## Production integration constraints

The production camera is now orthographic at pitch −50° and yaw −45°, with a shared projection basis for sprites, input, attached effects, minimap bearings and health bars. Floors remain in the world XY plane. Future camera changes must account for sprite and effect facing, foot anchors, directional poses, attachment offsets, projectile projection and movement orientation together. Rotating the camera cannot create missing painted side views.

Preserve ground/foot-based depth ordering. Tall illustrated arches and columns may need separate foreground and background pieces so players and essential warnings remain legible. Keep combat, collision, pathfinding, aura radii and world rebasing in existing world coordinates; projection must follow gameplay geometry.

The approved arch uses a render-only camera-depth clearance offset so its lower
quad corners cannot intersect the ground. This does not move the apparent foot,
logical collision or shared ground anchor. Decorative pillars that intersected
its beam and legs are removed. Apply the same clearance to associated art layers
and retain logical-foot-based translucent sorting.

This direction remains a 2.5D game with illustrated assets. A new 3D gameplay system is not implied. The full environment migration retains established gameplay geometry and progression.

## Combat waves art — September 13, 2026

The user authorized new enemy and pickup art in the approved coarse pixel style.
Original Shield Skeleton, separate three-state tower shield, Whirl Bat and spinning
obol coin sheets are preserved in `ArtSource/CombatWaves`, alongside their complete
built-in image-generation prompts. Prepared binary-alpha atlases use nearest
filtering, padded cells and measured shared pivots; no white matte or backdrop is
retained. Body and shield share a foot anchor, and the bat's body stays aligned
while its wings flap. These additions preserve the approved 50-degree view.

Combat feedback uses original code-drawn bitmap digits and dark strokes. White
damage displays only the number; critical hits use a red burst and healing a green
heart. No other cast, scenery or menu artwork is
replaced by this pass.

## Crossing and HUD refinement — September 13, 2026

Visible water is now deep, impassable ground terrain. Existing raised stone
bridges and site platforms remain dry crossings; ordinary walking and all player
dodges must respect the shoreline. The shared river layout drives drawing and
collision across streamed chunks. Keep the approved camera and the existing
water and stone artwork. Bridge edges are crisp enough to distinguish the route
from the water; optional ground overlays must not create misleading fords.

The timer is narrower and taller with larger centered numerals. A gold coin and
the collected run-Obol count sit beneath the minimap. Shrine offering emblems and
the Tab menu's small and large god emblems use matching restrained pixel borders
in stone and bronze; preserve the established icons inside those frames.

## Lighting and perceived shadows — September 13, 2026

The user approved compact dark pixel oval contact shadows like the supplied
gameplay reference. These now ground the hero, enemies and allied summons.
Flying bodies have a small visual hover with a smaller, fainter ground shadow.
On review, the user requested darker shadows: use a near-black center with
stepped pixel edges, and limit overlapping darkness in dense crowds.

Scenery uses its existing atlas silhouette for short directional ground shadows
cast down and right from the painted upper-left light. Torches and candles warm
nearby paving and characters; portals, shrines and the sanctuary beam contribute
their established colors. Combat light is brief and bounded. Essential warning
fills, projectile colors and interface art retain their own readable colors.
This is a material and presentation pass, preserving the approved camera,
ground anchors, collision, combat timing, terrain and saved progression.

The user also requested better spell projectile art in the Warden encounter.
Its generic gold dots are replaced with an original violet soul bolt, a bright
cyan/lavender core, dark indigo outline and short trailing wisps. Source art and
its generation prompt are preserved in `ArtSource/WardenProjectile`; use nearest
sampling and real alpha. The round core matches the existing 32-unit dangerous
diameter, while the trailing wisps are decorative. This change applies to hostile
Warden spells only and remains visible when optional effects are turned down.

See `Docs/Validation-Lighting.md` for review captures and measured limits.


## Mastery quest board and icons — September 15, 2026

**September 29 board layout revision:** retain this original Greek stone and
bronze artwork, existing icon sources and coarse sampling. The production
journal now uses distinct connected silhouettes inside the seven-by-seven
tile area, with one centered starter per fresh logical board. Mastery themes
have their own compact boards rather than sequential inventory pages. Keep
undiscovered occupied slots dark and recessed, without repeated question-mark
glyphs; unused cells retain the bare stone. Muted unfinished icons, colored
completed icons, thin selection borders and separate focus corners must stay
legible at normal and enlarged text settings. This changes layout and states,
not the camera, source art or previous world-art direction. Current rendered
verification is recorded in `Validation-QuestBoards.md`.

The new original `ArtSource/Mastery/QuestBoardBackground.png` uses weathered dark stone, restrained bronze framing and Greek reliefs. Its quiet interior supports the requested compact seven-column quest grid and adjacent detail panel. `MasteryIcons.png` is an unchanged four-by-four original atlas: eight power icons, four weapon-power icons and four head-item icons. Full generation prompts are preserved beside the sources. `Scripts/import_mastery.py` imports them with nearest sampling and no mipmaps. The camera and existing approved talent-tree art remain unchanged.

The art is imported and integrated. Render04 verified 44 actual game captures across three resolutions and enlarged text, with 1,165 checks passing. Representative images and the limits of the review are recorded in `MasteryMilestone.md`. These are isolated validation fixtures; source generation and import alone are not evidence of visual approval.


## Approved spell effects — September 15, 2026

The user approved all eight previews in `ArtSource/Concepts/SpellEffects-20260915`: Ember Fan, Cinder Trail, Fault Line, Granite Ring, Moon Scythe, Pestilent Bloom, Frozen Spikes and Searing Brand. These approve the effect identities and palettes; implementation and gameplay review are separate. The complete authorized cleanup is recorded in `Docs/SpellEffectCleanupPrompt.md`.

Ground footprints must follow world geometry through the approved camera. A circular Granite Ring is projected once; Fault Line follows its actual cast direction. Low fire patches and upright ice retain their grounded pivots. Production sprite imports preserve original sources, genuine alpha and coarse pixel sampling. Icons need a coarser native pixel scale and clean diamond-frame interiors.

The first runtime Fault Line was rejected by the user because it looked stretched and rectangular. Replace its atlas/shear mapping with the dedicated horizontal, tapered branching source in ArtSource/SpellEffects/FaultLine-v2.png; reveal it without transverse stretching. Approval of the initial concepts does not approve the rejected runtime capture.

The user also rejected the dense Cinder Trail wall of tall flames. Their newer direct reference takes precedence: a thin dark-red ember trail with scattered tiny orange flames. Use the separate four-frame `CinderTrail-v2.png`, low grounded height and lightly overlapping patches placed about half as often. The approved behavior still leaves connected burning ground; fading embers remain visible behind the sparse flames. Give upright patches and ice the shared camera-depth ground clearance so the floor cannot cut their lower edges.

## Power Evolution production art — September 30, 2026

The Evolution milestone retains the existing interface and camera. The rejected UI concepts are not production references. Original sources and generation prompts are preserved in `ArtSource/Evolutions`; 18 reusable forms provide four authored poses each. Branches combine these with suitable existing lightning, water, fire, vine and Moon Scythe resources. This is not a claim that each branch has a separate new atlas.

The Divine Spark uses a 32-pixel effective budget for its bronze vessel, flame, interface icon and yellow silhouette outline. Evolution actors and spell forms use a 48-pixel maximum canvas budget with nearest sampling, no mipmaps and thresholded real alpha. Measured frame bounds and explicit exclusion masks prevent adjacent-source pixels from bleeding into a frame. Do not display the high-resolution source directly or silently increase its detail budget to improve a preview.

Actual-game review permits one measured padding exception: LamentShade and HadesWolf keep roughly 32 occupied samples in body height instead of spending the budget on their unusually wide transparent attack canvases. Their stable canvas grids are 102×34 and 85×34; standing bodies remain below 48×48 samples. Extra canvas pixels represent padding or extended breath/attack reach, not higher-resolution body art. Preserve the source PNG and measured pivots, and verify the result beside existing actors at normal zoom.

Keep each actor's padded animation canvas and grounded foot anchor stable between poses. Fit actor height before extended weapons or breath width; keep the fixed isometric billboard. Attack poses must agree with contact timing: spear brace then thrust, ballista draw/release/reload, hound crouch then pounce, and the colossus's slam or raised standard. Actual paths, growth, launches and impacts distinguish Evolutions; rotation or tint of an unchanged picture alone does not.

`SamplingChecks.json` and `SamplingReview.png` verify measured cropping and coarse sampling only. Use actual gameplay captures at normal zoom for final readability and motion review, and record their limits in the release validation document. Production integration does not imply new user approval or replace the longer-term illustrated art direction.
