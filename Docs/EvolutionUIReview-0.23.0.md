# Evolution UI review — 0.23.0

Reviewed September 30, 2026. Final evidence is the twelve original PNGs in
`Saved/Validation/AscensionRuns/EvolutionVisual03User/Saved/Validation/Ascension/EvolutionVisual03`.
Each of the six screens was reviewed at 1920×1080 and 1600×900, with the normal
game camera and default interface scale. These are real HUD renders from a
detached audit profile, not concept art. No blocking clipping or visibility
issue remains in the reviewed screens. The final capture report records 91
passing checks, zero failures, ten corrected combat clips and twelve UI shots.

| Screen suffix (`UI-1920-` and `UI-1600-`) | Final visual review |
| --- | --- |
| `QueuedThirdUpgradeNotice.png` | The Moon Scythe eligibility announcement remains visible above the queued upgrade card. It states that a Divine Spark is required. The card's current/next crescent counts and eligibility line fit without clipping. |
| `EligibleOverview.png` | Weapon remains separately labeled free/no slot; one of six power slots is occupied. The rank-one power is eligible after three Lunar Volley purchases. Spark and eligible-power counts are distinct and readable. |
| `AllSixEligible.png` | All six eligible parent powers fit on one page. Each has a Choose button. Header, available Spark count, three-upgrade explanation and Back control are visible in both originals. |
| `BranchChoice.png` | Both Moon Scythe branch names and full descriptions fit. Each shows a one-Spark cost and Evolve button. The footer states that learned upgrades and the power slot are retained; Back remains visible. |
| `SparkWorld.png` | The small flame vessel is visible on reachable ground and matches the scene's coarse pixel detail at both sizes. |
| `SparkMarker.png` | The flame vessel and yellow silhouette outline are visible at the bottom-left screen edge in both resolutions, with a separate direction arrow and clear separation from the XP bar. Terrain is present in both shots. |

The six final parent-selection, branch-selection and queued-notice images have
the same SHA-256 hashes as their reviewed `EvolutionVisual01` counterparts.
Both updated overview images and all four updated Spark images were inspected
individually at original resolution.

## Capture follow-up

The first capture loaded the Spark texture/material at the UI sequence near
the end of the long run. Preloading alone did not resolve the issue: the
`EvolutionVisual02` audit correctly timed out without claiming UI evidence.
Source comparison with `RogueUIArt.cpp` then found that the Spark helper lacked
the existing Canvas materials' `CacheShaders(Background)` request. Checking
`IsComplete()` observes readiness but does not request the missing game feature
level shaders. The Spark marker/icon helper now performs the same one-time
background request as the established UI materials; it does not bypass the
readiness guard or block the drawing path.

The audit preloads and retains these assets from startup and waits for both
texture and material readiness, with a diagnostic timeout. It also explicitly
refreshes terrain after returning to the starting location while actor ticking
is suspended. The latter is an audit setup correction, not a terrain gameplay
change.

The corrected `EvolutionVisual03/UI-1600-SparkMarker.png` and
`EvolutionVisual03/UI-1920-SparkMarker.png` were inspected individually. Both
render the vessel and yellow outline; both render the floor. Their paired
`SparkWorld.png` images also retain the small world vessel with the off-screen
Spark marker hidden. These observations close the initial marker and terrain
capture findings; acceptance is based on visible output as well as readiness.

## Selection and state evidence

The completed `Evolution01` native report contains 57 successful tests, zero
warnings and zero failures. Its Evolution foundation checks exercise three
successful improvements, initial acquisition exclusion, combined rank/rarity
counting once, invalid/repeated selections, retained learned upgrades, one-slot
ownership, early Spark banking, duplicate collection rejection, streaming,
world rebasing and run reset.

A source review of the menu paths found no additional concrete regression:
Escape backs from branch selection to parent selection to the overview; Tab
closes the overview. Reopening resets its navigation state. Closing an overview
opened above a level-up restores the queued choice screen. Opening or cancelling
Evolution selection does not spend a Spark; the final transaction revalidates
the bank, parent eligibility and existing Evolution before committing.

## Limits

The branch-card screenshots cover the two Moon Scythe branches, not every
branch's longest text. The six-parent screen uses seeded eligibility. These
renders do not constitute a manual mouse/controller playthrough, timing review
of marker motion, increased-reading-scale accessibility pass, or full-run
balance validation. The native state tests and controlled damage comparison
are separate evidence; screenshot success must not substitute for them.
