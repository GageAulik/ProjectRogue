# Mirrored red lobby implementation

The user approved `ArtSource/ArtDirection/Lobby-DMD-Mirrored-Red-20261009/`
and requested implementation in-engine. This pass replaces the compact lobby
with the measured, horizontally mirrored branching layout. The concepts are
visual targets; the engine camera and constructed geometry govern perspective.

## Layout and camera

- Circular court at the layout origin, radius 527.34375 world units: 450 native
  pixels across at 2.34375 world units per native pixel.
- Western service wing, northeast monument/dealer, northwest spectral recess,
  southwest fire apron and southeast entrance causeway.
- Gameplay camera: orthographic width 1500, 16:9, pitch -50, yaw -45, roll 0.
  Ground-aligned straight edges project at +/-37.45371956 degrees; a horizontal
  circle projects with a height/width ratio of 0.7660444431.
- `RogueLobbyLayout.h` shares the finite floor, physical furniture footprints,
  service approaches, entrance and fire routes between rendering and movement.
  `MirroredRed-Layout-Manifest.json` records the measured placement.
- Audit overview uses a separate fitted camera; gameplay zoom is unchanged.

## Art implementation

Dark blue-charcoal cavern masses and actual cliff faces replace the old room
backdrop. Concentric slate courses, six inlaid medallions and a subdued compass
replace the square mosaic. A worn burgundy stone runner marks the forecourt.
Structural supports are connected to actual installations; duplicate stairs and
unrelated freestanding columns are removed.

The seven dimensional furniture families use uniformly enlarged versions of
their fixed-camera construction guides. Matching collision footprints, supports
and approaches are updated together. Their artwork is rendered directly from
the larger geometry onto larger native canvases at unchanged pixel density;
previous images are not resized. The dealer and merchant cloth are
burgundy, the spectral doorway is crimson, and the monument has a weathered
amber panel, crimson seal, dark iron coils and attached candles. Original campfire
art and character assets remain unchanged.

The first actual engine views exposed a perimeter-wide foreground reveal mask,
an overview-only campfire distance cutoff, and overlapping Equipment/Library
focus zones. Individual foreground-rock components, an uncapped finite fire
landmark and separated service approaches address those issues. The court uses
native stone texture, staggered joints and coarse wear; cave masses use broader
profiles. Crimson portal spill and warm monument candle spill stay localized.
Fresh screenshots and current test results are recorded separately below Saved,
rather than treating source changes as proof of their rendered appearance.

Use `Scripts/run_mirrored_lobby_native_bake.ps1`, then inspect all seven captures.
`select_mirrored_lobby_native_bakes.py` selects exact source bytes into a new
versioned directory. `import_mirrored_lobby_native_bakes.py` verifies the actual
camera, density, pivots, geometry containment, alpha, hashes and texture settings,
backs up the prior seven texture packages and imports to their existing runtime
paths. Historical Canopy source art, import restrictions and receipts are retained.

## Verification and delivery

Fresh evidence belongs under `Saved/Validation/MirroredRed-20261009/`. Historical
Canopy receipts are not evidence for this implementation. Review real engine
screenshots at gameplay zoom before selecting native art, then run current native
navigation/service tests and the production keyboard tour. The angle audit measures
real rigid edges and the actual circular-court vertices separately; organic curves
are not treated as cuboid edges.

Build local previews with `Scripts/build_lobby_restart_preview.ps1` after source
edits and native imports settle. Validate the exact packaged executable before
delivery. `Play-LobbyRestart.bat` selects the newest successfully verified local
preview. Save identities, service functions and expedition behavior are unchanged.
Drive uploads remain paused.
