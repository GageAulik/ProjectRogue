# Restless Host — 0.18.1

Implementation and verification record, September 17, 2026.

## Scope

The user's 0.18.0-siege Hoplite playtest ended in victory at 15:57, level 77 and
4,715 kills. Weapon damage was 27.5%; Stone Ward and Thornlash contributed 13.8%
and 13.5%. This pass retains recent combat balance and focuses on the requested
crowd size, shield barriers, target-connected vines, Ward impacts and art.
The report does not record boss arrival, so total run time cannot establish
boss fight duration.

## Tuning

Ordinary spawn cadence is unchanged through 60 seconds, then smoothstep ramps
to twice the former rate at 120 seconds. Restless Host adds +10% per rank to
that new baseline, reaching three times the former rate at rank five. Recovery
windows retain their duration and one-member waves. Final Surge uses eight
enemies every 0.10s at rank zero or approximately 0.0667s at rank five. These
are requested rates; actual successful spawns depend on space and capacity.

Base hostile capacity is 360, scaled to 540 by five Restless Host ranks.
Trial/miniboss/boss local limits remain 55/32/24; special schedules and six
Power Scroll rewards are unchanged. Restless Host costs 100/250/500/900/1400
obols and grants +12% equipment rarity weight per rank. Existing paid-cost
refunds and next-run snapshots apply; old profiles default to rank zero.

Stone Ward uses 2/4/6 stones plus Wild Concord's one. The baseline clockwise
angular speed is 112.5 degrees/s. Living Stone adds 20% speed per weighted value;
power tempo also affects orbit speed. Distinct per-rock contacts replace timed
cooldowns; continuous overlap does not deal a new hit on every render frame.
Swept arcs retain every direct target. Shard procs keep their separate secondary
effect behavior and cannot recursively trigger themselves.

Thornlash selects distinct reachable primary enemies. Vines grow for 0.25s and
remain visible for 0.55s. Each primary can branch to two new targets for 40%
damage; branches grow for 0.18s and last 0.4s after their start. Piercing
collateral remains, with one damage event per victim per cast. All primary
targets are reserved before weaker branches choose targets. Source and target
actors supply visual endpoints, including after movement and world rebasing.

## Artwork provenance

`ArtSource/Host/HelmIcons.png` and `BasicProjectiles.png` are unchanged built-in
image-generation outputs. Complete prompts are in `ArtSource/Host/Prompts.md`.
`Scripts/import_host_art.py` imports nearest-filtered textures and materials.
Helms use the shared 32px material sampler and 82% square fit; basic projectiles
use measured padded crops and coarse aspect-matched sampling. Weapon collision,
damage, flight speed and upgrade scaling are unchanged.

## Validation methods

Native regression checks cover powers, collisions, density, difficulty
transactions, saves, scroll rules and projected sprite clearance. The opt-in
`RogueHostVisualAudit` records twelve real-renderer scenes on normal terrain
using an isolated transient profile. Its final enclosure overview zooms out
only for review; production camera settings are unchanged.

The updated `RogueSiegeAudit` seeds real ordinary-health enemies to the selected
population limit, then measures live AI/director gameplay with six diagnostic
rank-three powers including Stone Ward and Thornlash. Expanded hero health
prevents premature termination; this fixture is performance evidence, not
survival or acquisition evidence. Separate counts distinguish seed population,
visible enemies, nearby threats and sustained density. Steady frame-time
samples exclude startup and one second after screenshots.

The optional full-flow balance driver uses real movement, combat, scroll
collection and choice eligibility. Any explicitly requested diagnostic Life
pool is reported and invalidates survival conclusions for that coverage run.

## Verification results

### Full-run acquisition flow

`HostFlowBase01` and `HostFlowMax01` completed real 900-second descents and
defeated the final boss. Both collected all six physical scrolls, defeated the
four scroll champions, and made exactly six acquisition choices, with zero
invalid offers or acquisition changes. Weapon upgrades remained separate.

| Run | Host rank | Run duration | Final run level | Kills | Weapon upgrades |
| --- | --- | --- | --- | --- | --- |
| HostFlowBase01 | 0 | 919.820s | 120 | 9,716 | 16 |
| HostFlowMax01 | 5 | 926.185s | 149 | 14,499 | 17 |
| HostFlowBaseFinal | 0 | 919.720s | 122 | 9,960 | 15 |

All three are fixed-step automated coverage runs using the explicitly configured
veteran profile: character level 50, item level 20 and 100 completed quests.
None used diagnostic Life or forced combat rewards. They are not fresh-save
survival measurements or human win-rate evidence. The initial base run acquired
Stone Ward at rank three; neither initial run acquired Thornlash. The native and rendered power
fixtures cover Thornlash independently. Reports are in
`Saved/Validation/HostFlow/<label>User/Saved/Validation/ChronicleBalance/<label>/FallenHoplite/Report.json`.

`HostFlowBaseFinal` reran the complete descent on the final gameplay code after
the moving-contact and pursuit-history fixes. It finished in victory, collected
all six scrolls from two exploration pickups and four defeated champions, and
made six acquisition choices with zero invalid offers or acquisition changes.
It naturally acquired both Stone Ward and Thornlash at rank three, alongside
15 separate weapon upgrades. It used the same configured veteran method and no
diagnostic Life. Wall time was 139.764 seconds; this is accelerated functional
coverage, not a rendered performance measurement.

### Native and visual checks

`HostNative03` ran all 198 native checks: 197 passed, with one shield fixture
failure. Its simulated dodge unintentionally re-enabled attacks, so critical
hits could break the shield before the blocking assertion. The fixture now
disables attacks after dodge initiation and verifies unchanged shield durability.
`HostNative04` reran all 25 encounter checks after that correction and the gated
performance diagnostics: 25 passed, zero failures or warnings. The final
gameplay implementation is covered by those two reports; this is not a claim
that the earlier full-suite invocation had zero failures.

Ward tests include 400 simultaneous contacts, per-rock independence, co-moving
overlap, immediate re-entry, relative-motion crossings, pursuit teleport
exclusion, pause, reset and rebasing. Thornlash checks exercise independent
targeting, all branches, reserved primary damage, moving endpoints, terrain and
measured sprite anchors. Separation forces exactly match the old full scan,
including live movement, pursuit relocation, duplicate registry rows and rebasing.
The sparse 540-enemy fixture reduces candidate checks from 291,600 to 7,511;
that fixture alone is not evidence of a real-game frame-rate improvement.

Five copied profiles (save versions 6, 8, 9, 10 and 11) passed exact retained-data,
backup, reload and unchanged-input checks in `HostNative03-CopiedProfiles.json`.
No human profile was used by the diagnostic runs.

`HostVisual05` passed 86 checks and produced twelve real-renderer captures.
The helm screenshots were inspected for full silhouettes, coarse pixels,
padding and corrected brightness. Explicit sampled-path assertions prevent
a full-resolution fallback from being mistaken for successful coarse rendering.
The shared UI material converts linear texture samples to the HUD's sRGB output;
world materials and original source PNGs remain unchanged. The other captures
cover eight projectile headings per weapon, six/seven stones, downward vine
growth, primary/branch endpoints, the difficulty screen and a complete shield ring.
The real-terrain ring fixture placed all 71 members after eight reachable-site
attempts; this establishes possible safe placement, not a placement success rate.

Reports live under `Saved/Validation/Mastery/HostNative03`, `HostNative04`, and
`Saved/Validation/Host/HostVisual05User/Saved/Validation/HostVisual/HostVisual05`.
The integration build succeeds; the pre-existing art-preview `Top` initialization
warning is outside this pass.

### Rendered performance

These measurements used an Intel Core i9-10850K and NVIDIA GeForce RTX 3090 at
1920x1080. Each row is one approximately 25-second live stress run, using the
fixture described above. Peak population equals the seeded population and the
configured capacity in every row; sustained population is the mean living
count during sampled gameplay. Visible counts are actual projected enemies,
not the configured capacity. Frame times are milliseconds.

The Editor runs exposed a real limit at maximum density: both 540-enemy runs
failed the 33.333ms p95 target. The second includes the spatial index and later
gameplay fixes, so those two Editor runs do not isolate its effect.

| Editor run | Peak population | Sustained population | Peak visible | Samples | Mean ms | p95 ms | p99 ms |
| --- | --- | --- | --- | --- | --- | --- | --- |
| HostStressBase01 | 360 | 358.21 | 253 | 823 | 23.140 | 28.180 | 32.558 |
| HostStressMax01 | 540 | 538.31 | 365 | 490 | 38.956 | 46.252 | 57.536 |
| HostStressMax02 | 540 | 538.26 | 374 | 465 | 40.997 | 54.276 | 64.648 |

The Shipping build passed the 30-FPS p95 budget at both capacities, with the
real crowd retained. `HostShipBase01` passed 12/12 checks; `HostShipMax01` and
the full-scan comparison each passed 17/17. Every steady sample in these three
runs retained at least 85% of its configured population limit.

| Shipping run | Peak population | Sustained population | Peak visible | Samples | Mean ms | p95 ms | p99 ms |
| --- | --- | --- | --- | --- | --- | --- | --- |
| HostShipBase01 — index | 360 | 358.01 | 258 | 2,150 | 8.844 | 10.365 | 11.750 |
| HostShipMax01 — index | 540 | 537.85 | 370 | 1,395 | 13.637 | 15.665 | 18.395 |
| HostShipMaxFullScan01 — original scan | 540 | 538.14 | 371 | 1,052 | 18.097 | 22.284 | 38.833 |

The maximum-density comparison uses the same Shipping executable, seed,
fixture and limits; an unattended-audit-only flag selects the original scan.
The index measured 0.658ms per frame for separation queries and movement
notifications, versus 3.985ms for the original scan. It considered 12.61
candidates per query instead of 538.25. All 947,593 indexed queries used the
live engine-frame path; none entered the manual-test rebuild path. There were
1.945 rebuilds per frame on average (maximum 20), so this confirms useful
speedup despite remaining invalidation work. The baseline index cost was
0.349ms per frame. Query timing includes rebuild time; rebuild time is not
added again. These counters cover all live audit frames, unlike the steady
frame-time sample above.

Steady samples exclude the first four seconds after scene setup and one
second after each screenshot request. The reports retain uncensored live
frame data: Shipping all-frame p95 values were 10.490ms, 16.451ms and 21.724ms
for baseline, maximum and full scan respectively; corresponding worst frames
were 236.846ms, 271.526ms and 270.436ms. Passing the steady p95 target does not
mean every frame stayed within budget. These are single runs on one machine,
not repeated benchmarks, hardware-wide guarantees or whole-run performance
coverage. Live timestep differences also change the exact combat history;
the comparison preserves the scenario and real density, not identical actor
trajectories or sample counts.

Raw reports and captures are under
`Saved/Validation/Siege/<label>User/Saved/Validation/Siege/<label>/`.
### Shipping package

`Host-20260917` built, cooked and archived successfully as Windows x64 Shipping.
`HostShipVisual01` passed all 86 checks on the cooked assets, including actual
coarse helm sampling, and its rendered helm and spell captures were reviewed.

The portable release is `Releases/ChroniclesOfStyx-0.18.1-host-Windows-x64`, with
a sibling ZIP (463,791,752 bytes; 34 runtime files). Packaging verified ZIP CRCs,
required runtime/licensing files and exclusion of saves, source, logs and
development metadata. `Saved/Validation/Host/Package.json` records the manifest.
ZIP SHA-256:
`82305663514540af95deb4c45dd0518ac14dcd3fb5e2289216a5b4cfb6b506e5`.

The root launcher now prefers this release. The final playable build is left
closed as requested; unattended validation uses separate profiles and exits.

The optional `HostShipFlowBase01` was interrupted after discovering that Shipping
disables the engine's benchmark/FPS switches; it supplied no completed result.
The accelerated flow launcher now rejects `-Packaged` rather than labeling a
real-time run as fixed-step. Cooked-build coverage comes from the visual and
live crowd audits above; final end-to-end acquisition uses the Editor runtime.
