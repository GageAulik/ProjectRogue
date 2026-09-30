# Late Ashen Dunes verification — 0.21.4-onslaught

## Scope

The final five minutes gain a smooth reinforcement/population ramp, continued
pressure through former recovery windows, and two tougher ordinary variants.
The Shores and pre-15:00 Dunes retain their prior rules. Scheduled encounters
remain independent; six Scroll opportunities and existing fixed rewards remain.
Extra ambient enemies retain a spawn-time gear/heart scarcity factor even when
killed after the boss deadline. At 20:00, normal boss support resumes without
deleting survivors or delivering a backlog of ambient waves.

## Native and visual checks

All **20 selected native tests passed** in `Native01` (86.32 seconds).
Evidence: `Saved/Validation/DunesLate/Native01/index.json`; exact filters are
recorded in `Saved/Validation/DunesLate/NativeFilters.txt`.

Coverage includes continuous ramp boundaries, normal/rank-five population caps,
full-sprite offscreen placement at two camera widths, clear reachable ground,
unchanged early/Shores pacing, stable ordinary identities, variant stats and
authored art, real lunge/volley timing, contact during casts, persistent shots,
pause/rebasing, loot normalization through the boss transition, six Scrolls,
run reset, no ambient catch-up, and independent champions, rings, pincers and
final boss delivery. Existing spatial separation and difficulty-save checks pass.

After the blocker optimization, `Native02` passed four related density,
separation, pincer and ring tests (12.41 seconds). The new equivalence test was
initially absent from Unreal's cached source list, so Editor03 refreshed that
list and succeeded in 20.03 seconds. `Native03` then ran and passed
`FormationBlockerCacheMatchesFullScanAndLiveState` (0.10 seconds), including
same-frame movement, assignment/release, shield break/death, registry order,
rebasing, destruction, reset and one membership build across 80 queries.
There are **21 distinct passing native tests** overall; combined evidence is
`Saved/Validation/DunesLate/NativeSummary.json`.

The editor build succeeded in 64.62 seconds. The existing unrelated C4701
warning in `RogueArtPreviewAudit.cpp` remains. Its log also contains the existing
nonfatal first-header diagnostic for `RogueShieldPincerSchedule.cpp`; the build
result is successful. The final editor rebuild, including the blocker cache
and focused audit selection, succeeded in 235.52 seconds.

Rendered review passed **28 checks with zero failures** and saved seven scenes
at 1600×900 with normal camera width 1,500. Both ordinary/variant pairs retain
distinct silhouettes at the same pixel budget. Actual authored warning, lunge
and volley poses were advanced, with clean matching footprints and released
bolts. A staged 90-enemy crowd retained readable warnings near the player with
normal and reduced effects; outer bodies obscure some ground as expected.

Evidence: `Saved/Validation/DunesLate/Visual01User/Saved/Validation/DunesLate/Visual01/`.
The crowd deliberately starts two simultaneous warnings for presentation review;
it does not establish production attack concurrency or worst-case performance.

## Paired density comparison

The bounded comparison planned seeds 714 and 170218, each at Restless Host ranks
zero and five, with late pressure disabled/enabled for each pair. It advances
the actual director, terrain, movement, abilities and projectiles at 20 Hz from
14:00 through 20:10. Earlier rings/pincer are marked completed and the first
three champion rewards available; the fourth champion, late pincer and Talos
arrive through their real scheduling logic.

The protected player stays stationary at normal zoom. Every second, up to eight
nearest nonboss enemies within 650 units and clear terrain receive 160 magical
damage. Real health, resistance and shields apply. Ordinary kill rewards, player
attacks and acquisition screens are held; actors are removed only after lethal
hits. This controls the comparison without modeling a particular character build.

The 20 Hz update and one-wave-per-update rule can limit the final surge's
requested reinforcement throughput. Population and nearby-enemy samples are
actual simulated results, rather than multiplying old counts by tuning targets.
CPU timings cover the scripted updates; they exclude rendering and full engine
scheduling and must not be presented as packaged FPS. This is not a human
survival or complete character-balance test.

The first batch (`Comparison01`) reached its 480-second safety bound after
three complete scenarios: seed 714 normal before/after, and rank five before.
Its report retains 34 passing checks and one failure for the time bound, with
no completed-scenario gameplay assertion failures. Seed 170218 was not reached;
the broad batch was not repeated. The audit now supports selecting only missing
cases and checkpoints completed cases before starting the next one.

Measured seed-714 normal results before the shield-blocker lookup optimization:

| Run window | Old mean nearby ordinary enemies | Revised mean | Ratio |
| --- | ---: | ---: | ---: |
| 15:00–17:00 | 394.79 | 828.09 | 2.10× |
| 17:00–19:00 | 395.34 | 1,122.19 | 2.84× |
| 19:00–20:00 | 406.17 | 1,233.87 | 3.04× |

Nearby means within 650 world units. Peak ordinary population increased from
414 to 1,242, with 94 tougher variants alive at peak. Longest gap between
ordinary arrivals into view fell from 3.20 to 1.75 seconds. Sampled births were
all on clear ground and offscreen. The fourth champion arrived at 14:00.05,
the pincer at 16:31.85, and Talos at exactly 20:00; six Scroll records remained.

The stress condition also exposed a CPU headroom risk: scripted-update p95 rose
from 17.81 to 50.22 ms at normal difficulty (old rank-five baseline: 27.50 ms).
These are pre-optimization editor measurements under a stationary, deliberately
low-kill-rate fixture, not packaged FPS. They do not certify smooth performance
at the new maximum crowd size. The full-registry scan used by ordinary shields
for ring/pincer blockers was identified for a behavior-preserving narrowing.

Ordinary shields now reuse an ordered list of intact ring/pincer members during
each world tick, reading positions and intact state live. Formation changes,
registry changes and new frames refresh membership; manual calls always refresh.
This removes the repeated complete-crowd scan without changing collision rules.

Evidence: `Saved/Validation/DunesLate/Comparison01User/Saved/Validation/DunesLate/Comparison01/Report.json`.

The focused recovery run (`Comparison02`, first case 3, count 1) attempted only
seed 714 at rank five with revised pressure after the cache change. It also
reached the 480-second safety bound before the scenario finished: seven setup
checks passed and the time-bound check failed. The harness retained no completed
scenario for this run. No further broad or focused reruns were started.

Consequently, high-rank cap/placement/scheduling behavior has native-test
coverage, but there is **no completed revised high-rank population comparison,
no second-seed comparison and no measured post-cache performance gain**. The
release needs a human frame-rate check during the final five minutes, especially
at high Restless Host. Do not describe the whole simulation suite as passing.

Evidence: `Saved/Validation/DunesLate/Comparison02User/Saved/Validation/DunesLate/Comparison02/Report.json`.

Audits use explicit transient-profile flags and isolated user directories.
The finished packaged game was not launched.

## Shipping package

Windows Shipping build, cook, stage and archive succeeded (`BuildCookRun`:
309.49 seconds). All **676** recorded Source, Config and Content inputs retained
their hashes. Evidence: `Saved/Validation/DunesLate/Shipping.log` and
`Saved/Validation/DunesLate/BuildInputVerification.json`.

Release: `Releases/ChroniclesOfStyx-0.21.4-onslaught-Windows-x64.zip`.
The package contains 34 runtime files, required notices and prerequisites;
four development metadata files were excluded. ZIP CRC verification passed,
with no saves, logs, source or private development folders included.
Evidence: `Saved/Validation/DunesLate/Package.json`.

- ZIP: 492,981,410 bytes; expanded runtime: 643,474,785 bytes.
- SHA-256: `581888b6daed62d13e879be8fb3426f89d6edb2895ec99ce2bab7b71ab765271`.
- The previous 0.21.3 ZIP still matches its recorded SHA-256. The launcher now
  prefers 0.21.4 and retains previous fallbacks.
- The finished package was **not opened**, as requested. Rendered review used
  the editor's offscreen game runner.
