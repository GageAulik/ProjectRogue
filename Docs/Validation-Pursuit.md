# Pursuit activation verification — September 11, 2026

The local `ProjectRogueEditor Win64 Development` build succeeded. The final module includes the melee/XP/pursuit/Warden changes, the stationary-object render fix for manual rebasing, and interaction prompts that avoid existing HUD text. No shareable package was created.

## Native and rendered checks

- `Saved/Validation/PursuitNative-Final/index.json`: 50 passed, zero failed or skipped.
- `Saved/Validation/Pursuit/Final1600/Report.json`: 270 passed, zero failed; 1600×900, reading scale 1.0, 18 fresh screenshots.
- `Saved/Validation/Pursuit/Final1920LargeText/Report.json`: 270 passed, zero failed; 1920×1080, reading scale 1.35, 18 fresh screenshots.

Visual inspection confirmed unclipped XP crystals, actual spear thrust release, upright staff/army art, oriented bow projectiles, imported Warden warnings, and all seven fresh/used/failed site bodies after world rebasing. Prompt text clears the timer, chapter and announcement. Prompts and the synthetic gallery banner can still cover portions of prop art; this is overlay occlusion, not disappearing render objects.

The first rendered pass exposed stationary site proxies left at old world coordinates. `RogueArena` now marks per-actor render transforms dirty during its manual shift. Final audits also check recent on-screen rendering instead of trusting CPU visibility flags alone. Editor texture readiness and Treasure's distinct atlas path are checked explicitly.

## Normal-rule seeded observations

Fresh reports and completion markers are under `Saved/Validation/ChronicleBalance/Pursuit-Activation-131071/<character>/`. No runtime errors, assertions or ensures appeared. Bots used starter equipment, default run duration and ordinary acquisition rules with seed 131071; Hecate tested both maintained-army paths. No damage/health/time overrides were applied.

| Starter build | Outcome | Warden fight | Prior matched-seed fight | First foundation |
| --- | --- | ---: | ---: | ---: |
| Hoplite | Victory | 105.86s | 75.40s | 11.72s |
| Atalanta | Victory | 13.73s | 7.42s | 27.43s |
| Hecate skeleton army | Victory | 10.48s | 3.77s | 29.62s |
| Hecate ghost army | Victory | 18.25s | 4.65s | 19.82s |

All reached Warden phase three. Hoplite and Atalanta encountered all three attack families; the armies encountered seals and wake. Approximately 15,500 Warden health at the normal deadline is derived from authored tuning, not a serialized maximum-health metric. The bots ran before the final render-transform and prompt fixes; combat balance code is unchanged. These results support functionality and increased durability, not equal build strength or human difficulty. Minion builds still defeat the Warden much faster than Hoplite.

## Bounded synthetic load

The final rendered samples ran without the normal-rule bots competing for CPU time. Each held 160 enemies, 24 allies, up to 321 projectiles and 512 XP records represented by at most 256 physical crystal actors. All stayed within runtime ceilings (384 projectiles, 24 allies, 256 XP actors). Each collected 360 actual frame intervals.

| View | Mean frame interval | p95 frame interval |
| --- | ---: | ---: |
| 1600×900 / scale 1.0 | 10.300ms | 11.027ms |
| 1920×1080 / scale 1.35 | 10.158ms | 10.941ms |

These short end-to-end engine/render samples exclude setup and screenshot holds. They are not GPU-only benchmarks or a sustained hardware guarantee. Exact observations and methodology are in each audit's `Stress.json`.

## Preserved player data

All seven profile files match `Saved/BeforePursuitActivation.json` byte counts and SHA-256 hashes after the tests and bots. The audits additionally preserved settings and absent-file state. `Saved/PursuitActivation.json` records the checks. The existing friend ZIP remains unchanged, SHA-256 `0AA4DB4C618D892054217F6C6BF6C4AAD302D8DA4F9756D90CB77AB37841E5DB`.

Persistent per-character overall levels and level rewards remain deferred. The normal playable session uses the user's existing profile and is launched separately from all unattended/transient fixtures.
