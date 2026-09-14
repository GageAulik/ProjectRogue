# Production environment validation

## Cleanup verification — September 12, 2026

- Editor compilation: `Saved/Logs/Build-EnvironmentCleanup-02.log`, succeeded.
- Native suite: `Saved/Validation/EnvironmentCleanup-Native-01/index.json`,
  **85 passed, zero warnings or failures**.
- Rendered cleanup audit: `Saved/Validation/Environment/Cleanup-01/Report.json`,
  **247 passed, zero failures**, at **1600x900**, in 38.461 simulation seconds.
  All 20 requested screenshots were written, and every capture reported zero
  HUD text overflow. Save and viewing-settings bytes remained unchanged, with
  no newly created player saves or settings files.
- Verified removal of active lobby parallax, retained ordinary world-art fading
  and recovery, all five existing lobby station interfaces, foliage against
  stone, full arch clearance and collision-free passage from three positions,
  normal descent, streamed scenery regeneration, shrine return, existing enemy
  combat, the river ford, and reconstruction of the lobby on return.
- HUD captures cover 37% and 100% XP, 00:45 and 12:34 timers, a real active
  Survival Trial at 34.29% progress, and its real return-to-zone warning. The
  long timer/full XP values are audit-only display fixtures, not a twelve-minute
  playthrough. The larger-reading-text captures use a 1.35 text scale.
- The three-second combat sample observed average 116.27 FPS and a p95 frame
  interval of 18.91 ms, with 37 living enemies at capture. Scenery updates had
  a lifetime mean of 0.087 ms across this audit. These are local observations,
  not a before/after performance comparison.

The sanctuary, first and distant level, revisited shrine, combat, river ford,
and returned-lobby captures were visually reviewed. No new opaque sprite
rectangles, missing scenery, or floor clipping were identified in these views.
Remaining visual limits include the very straight water-to-paving boundaries
at the ford and player visibility inside a tightly packed crowd; successful
assertions do not resolve those visual concerns.

### Final cleanup verification

- `Saved/Logs/Build-EnvironmentCleanup-03.log` succeeded after the final portal
  and shrine attachment refit. No gameplay or animation timing changed.
- `Saved/Validation/Environment/Cleanup-02/Report.json`: **247 passed, zero
  failures**, at **1920x1080**, in 38.477 simulation seconds. All 20 screenshots
  were written. Player save/settings checks and HUD overflow checks passed.
- Reviewed the final portal and shrine station captures, revisited level shrine,
  arch front/passage views, and partial/full XP objective HUD captures. Portal
  glow fits within the gate above the steps; flames sit in their basins. Arch
  bases remain complete without the overlapping decorative columns. Timer and
  progress bars remain contained at normal and 1.35 reading scales.
- The final observed three-second combat sample averaged 115.85 FPS with a p95
  frame interval of 18.67 ms. This is not a before/after benchmark.
- The real editor profile's SHA256 remained
  `CDA3A93619FE5579F0B08E4C0D8294793E1E28B6CADB7DBDDF2EF9C9DE09A4F0`
  before and after both cleanup audits. The native suite result above predates
  only the measured art UV replacement and final visual effect attachment refit;
  those changes were exercised by the rendered audits.

## Previous environment verification — September 12, 2026

- Editor compilation: `Saved/Logs/Build-Environment-05.log`, succeeded.
- Imported family: 40 measured alpha sprites, five ground surfaces and five
  materials; source hashes recorded in `Saved/EnvironmentAssetImport.json`.
- Native suite: `Saved/Validation/Environment-Native-04/index.json`, **85 passed,
  zero warnings or failures**. Includes 5,408 seeded layouts and the exact dense
  seed regression across 100 actual streaming jumps. That seed peaked at 859
  rendered pieces; each chunk now has a deterministic 47-component maximum.
- Final rendered audit: `Saved/Validation/Environment/Production-04/Report.json`,
  **192 passed, zero failures**, at 1920x1080, with ten captured screenshots.
  Rendered views were reviewed for perspective, transparency and readability.
  A preceding 1600x900 pass also verified the lobby, parallax and normal level.
- Final three-second combat sample: average 134.4 FPS, p95 frame interval 15.45 ms,
  with 36 living enemies at capture. Scenery updates averaged 0.099 ms over the
  audit lifetime; this is a local observation, not a before/after benchmark.
- Player save and existing viewing-settings bytes remained unchanged throughout
  the isolated audits. The ordinary game uses the existing profile normally.

The earlier failed checks are retained in their original reports. Corrections
included reachable foreground placement, the obsolete camera-direction fixture,
a per-chunk decoration budget, and deriving river-crossing test input from the
actual camera basis. Existing collision and component-budget assertions were
preserved. No balance conclusions are inferred from the short combat sample.

## Repeating the production audit

The opt-in `-RogueEnvironmentAudit` exercises the normal sanctuary and expedition.
It does not enable `RogueArtPreview` or replace characters with painted studies.
Use a fresh `-RogueEnvironmentLabel=...` for each run, with a rendered game viewport.
Outputs are written to `Saved/Validation/Environment/<label>/Report.json` and the
screenshots listed in that report. Build/import work must finish before running
this check. The report records actual HUD bounds and supplied display states;
normal world-occlusion checks use a real walkable position behind the portal.
The removed parallax layers must not produce snapshots or tagged components.

The audit starts with a temporary profile. Progression and settings initialization
have explicit no-persistence guards for this flag, even without `-unattended`.
Before gameplay, it snapshots existing `.sav` files and Windows/WindowsEditor
viewing settings, then verifies exact bytes and absence of newly created saves.
The shipped profile is never loaded or selected for editing.

Checks cover the approved camera, original player sprite, actually used imported
environment textures and materials, ambient animation, absence of active lobby
parallax, retained ordinary scenery occlusion, all five existing lobby interfaces
and their artwork, arch clearance and passage collision, real screen-relative movement,
minimap bearings against real screen projection, streamed site visibility and
collision approaches, exact terrain regeneration after unloading and rebasing,
preserved logical site positions, multiple run seeds, a seeded river's water
material and real bank-to-bank movement through its ford, and returning to the lobby.

The combat capture uses existing enemies and real combat. Audit-only teleporting,
health restoration, and a temporarily high experience threshold keep the scene
available for visual inspection; this is not a balance or survivability test.
Native generation tests independently validate layout connectivity and placement.

Combat timing records three seconds of observed world-tick wall intervals after
a half-second settling period, reporting average FPS and the 95th-percentile
frame interval. It also records viewport size, camera width, live component and
enemy counts, and the arena's CPU scenery-update statistics at that moment.
These are observations of this audit scene, not a comparison with the old art
or a guarantee of performance at maximum enemy population.

Screenshots require visual review for composition, grounded perspective,
transparency, animation appearance, and combat readability. Successful assertions
alone do not establish visual approval or performance quality. The audit has a
120-second simulation / 300-second wall-time bound and exits with status 1 if any
check fails. Its report records checks actually executed, not intended coverage.
