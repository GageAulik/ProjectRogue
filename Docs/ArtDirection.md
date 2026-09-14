# Art direction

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

All intentional spinning and orbiting motion must run **counterclockwise as seen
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
