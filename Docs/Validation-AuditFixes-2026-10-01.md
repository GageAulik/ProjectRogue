# Audit fixes — validation

This pass addresses the findings in `Audit-FullGame-2026-10-01.md`. It preserves the existing Causeway art refinement and saved identities. The published 0.25.0 ZIP remains unchanged.

## Fixes

- **F1:** Ranged basic attacks and ordinary summons store one captured delayed Echo per eligible root instead of overwriting one pending repeat. Queue cleanup covers reset, death and summon pooling; pause freezes the clock, and summon origins follow world rebasing.
- **F2:** Cached scroll drafts reconcile current paid reservations without changing unaffected cards, their rarities or the random stream. A monotonic acquisition counter governs scroll lock renewal and expiry, independently of level-up choices and old draft generations.
- **F3:** Funeral Processions steer toward their permanent slots through terrain-aware waypoints before applying each frame's speed budget. Their local detour no longer requires a movement step larger than one unit. Other formations keep their original detour threshold.
- **F4:** Distant, idle ordinary Mourning Idols outside the padded view are retired without the defeat/reward path. Protected encounters, active formations, constructs, committed attacks and nearby enemies remain. Population and reward bookkeeping are released immediately.
- **F5:** Lock messages distinguish the next Power Scroll from the next level-up. Artemis' Last Light describes its real delayed Echo and additive Echo-damage bonus.
- **Dense lightning:** Each cast reuses stable, ordered neighborhoods across its chain waves. Assigned endpoints receive direct eligibility/contact checks instead of a full crowd scan on every active frame. Deduplication preserves registry order and distance ties. Damage budgets, chain limits and terrain checks are unchanged.
- **Test maintenance:** Six stale combat/item expectations now check the existing gameplay rules. Copied-profile migration validates deterministic migration fields and preserves the actual first migrated achievement boards across reload, rather than generating a second random expected layout.
- **Compiler warning:** Optional art-preview projection coordinates are explicitly initialized; projection success remains required before assertions use them.

## Completed focused checks

The Editor build succeeded. The first compile caught a test-only private-access error; the lightning registry assertions were moved into the existing authorized `UnleashedAttackOwnershipAndScaling` fixture. The incremental build then succeeded with no compiler warnings reported.

`Saved/Validation/AuditFixes-20261001/Focused01/Report/index.json`: **20 passed, no failures or warnings**.

- All six original gameplay reproductions now pass, with additional lifecycle and lock-renewal coverage.
- The reachable 0.133294s bow attack interval emits 18 roots and exactly 18 Echoes after draining the final delay. The original audit emitted no Echoes during sustained attacks.
- The reachable 0.153062s summon interval deals 2,256.680 root-only damage and 3,384.961 with Echo: the expected 1.5 multiplier, including the final pending repeats.
- Processions cross the actual authored gap at 30, 60 and 120 Hz without leaving the floor, exceeding their speed budget, filling a defeated slot or altering that casualty's XP. Outer-column ending X positions after 240 simulated seconds are 19,548.570, 19,548.903 and 19,548.912; the original 60 Hz case remained at 21,405.209.
- The saturated Idol fixture releases capacity for ordinary reinforcements and preserves nearby/attacking/scheduled controls, rewards and subsequent encounter admission.
- Four copied profile versions (6, 8, 9 and 10) pass both migration/reload checks, retaining 29, 68, 160 and 267 items respectively. Original input bytes remain unchanged.
- Lightning duplicate-registry checks preserve exact per-victim damage and contact counts for both Thunderbolt Evolutions. A removed endpoint cannot be damaged or enable downstream chain hits.

## Full regression and stress verification

`Saved/Validation/AuditFixes-20261001/Full01/Report/index.json`: **320 tests completed: 319 passed, one failed, no warnings or pending tests**. This includes the actual copied-profile fixtures, all six original gameplay reproductions, the additional Echo and reservation lifecycle tests, the 348-case controlled Evolution comparison, and all six default maximum-damage stress samples.

The full run exposed a regression in the first movement fix: allowing sub-unit detours for all formations changed how Dunes shield escorts settled beside an atomic ring. `TwoTimedRingsArriveOffscreenAndApproach` failed its approach assertion. The correction limits that detour rule to Funeral Processions and restores the exact original predicate for every other role; ring geometry, paths and test assertions are unchanged.

The corrected Editor build succeeded (`Build03.log`, 18.04 seconds, no compiler warnings). `Movement02/Report/index.json` then passed both affected tests, without warnings:

- `ProjectRogue.Dunes.World.TwoTimedRingsArriveOffscreenAndApproach`.
- `ProjectRogue.FullAudit.World.ProcessionCrossesAuthoredGapAcrossFrameRates`.

The final combined outcome is **320 distinct tests with passing results, no unresolved failures and no warnings**. This combines the full run with the two passing tests after the correction; it is not a claim that the entire suite was run again. The long multi-seed live-ring test had passed in the full run and was not unnecessarily repeated.

Source fingerprints show that only `RogueEnemyFormations.cpp` changed after the full run started. Every source file matches the final rerun's fingerprint. `git diff --check` passes. Machine-readable results, source comparisons and performance evidence are recorded in `Saved/Validation/AuditFixes-20261001/Summary.json`.

### Dense-lightning comparison

All six default maximum-investment samples complete their five-second warmup and thirty measured seconds under the unchanged 120-second wall limit. These are not a repeat of the exhaustive 696-case matrix.

| Evolution / crowd | Earlier audit wall time | Fixed wall time | Comparison |
| --- | ---: | ---: | --- |
| Storm Sovereign / 100 | 53.74s | 19.48s | Exact damage, contacts, casts and target coverage |
| Thunderhead / 100 | 49.35s | 17.28s | Exact damage, contacts, casts and target coverage |
| Storm Sovereign / 250 | 118.14s in the successful isolated repeat | 41.46s | Exact damage, contacts, casts and target coverage; 64.9% shorter wall time |
| Thunderhead / 250 | Timed out at 120.59s after 26.4 measured seconds | 40.01s for all 30 measured seconds | Completes under the original limit; prior sample was incomplete |

The base Thunderbolt samples also retain exact damage and contact results. Storm Sovereign's 250-target case preserves 89,286,632.6875 observed damage, 115,214 hits, 137 runtime casts, 63,789 runtime contacts and 180 distinct victims. Thunderhead's 250-target case now completes with 87,954,382.6875 observed damage, 115,603 hits, 137 runtime casts, 66,568 runtime contacts and 124 distinct victims. Its earlier incomplete sample cannot establish full-window exact parity; both Thunderbolt Evolutions additionally pass the targeted duplicate-registry and removed-endpoint assertions.

These elapsed times include the audit simulation and logging. They demonstrate removed stress-test timeouts and preserved comparable outputs, not a measured improvement in live-game frame rate.

## Scope

These are source fixes and native checks, not a new playable package. No build was launched for play, no live player profile was changed, and no release tag or published artifact was replaced. Headless simulation timings do not establish gameplay frame rate. Visual taste and complete expedition pacing still require human playtesting.
