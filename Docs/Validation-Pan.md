# Pan milestone validation

This checkpoint covers the scope in [PanMilestone.md](PanMilestone.md): Pan as the ninth divine school, eight Pan powers, Titan's Reach, useful wolf range paths, four-choice blessing shrines, and the compact combat HUD. It records local editor validation; this milestone does not request or validate a new distributable package. Existing packaged friend builds are retained.

Timestamps below are UTC, as recorded by the reports. The final portrait presentation and independent player-save/archive checks have passed.

## Verified results

| Check | Evidence | Result |
| --- | --- | --- |
| Full native suite | [PanNative-Final/index.json](../Saved/Validation/PanNative-Final/index.json), `2026.09.12-01.17.23` | **64 passed, 0 warnings, 0 failed, 0 not run**; 12.16 seconds reported test duration |
| Standard rendered Pan audit | [Pan/Standard-02/Report.json](../Saved/Validation/Pan/Standard-02/Report.json), `2026-09-12T01:18:31.761Z` | **264 passed, 0 failed**; 1600 × 900, reading scale 100%, 29 screenshots |
| Final contrast-only C++ change | [Build-Pan.log](../Saved/Logs/Build-Pan.log) | `ProjectRogueEditor Win64 Development`: **Succeeded**; `RogueVFX.cpp` compiled and editor module linked, 11.46 seconds total |
| Targeted native regression after the contrast change | [PanContrast-Native/index.json](../Saved/Validation/PanContrast-Native/index.json), `2026.09.12-01.22.30` | **1 passed, 0 warnings, 0 failed**: `ProjectRogue.Refinement.PooledFramesPauseRebaseAndCleanup` |
| Final contrast, larger reading scale | [Pan/Reading135-02/Report.json](../Saved/Validation/Pan/Reading135-02/Report.json), `2026-09-12T01:23:38.791Z` | **288 passed, 0 failed**; 1920 × 1080, reading scale 135%, 33 screenshots, 31.118 seconds |
| Broader Wayfarer rendered regression | [Wayfarer/Pan-Regression/Report.json](../Saved/Validation/Wayfarer/Pan-Regression/Report.json), `2026-09-12T01:25:32.181Z` | **627 passed, 0 failed**; 1920 × 1080, reading scale 135%, 77 screenshots, 61.688 seconds; protected files unchanged |
| Final portrait-only C++ change | [Build-Pan-Portrait.log](../Saved/Logs/Build-Pan-Portrait.log) | **Succeeded**; `RogueWayfarerHUD.cpp` compiled and editor module linked, 11.85 seconds total |
| Final portrait presentation | [Pan/Portrait-03/Report.json](../Saved/Validation/Pan/Portrait-03/Report.json) | **264 passed, 0 failed**; 1600 × 900, reading scale 100%, 29 screenshots, 28.489 seconds |

The standard audit and full 64-test suite precede the contrast-only VFX change. Its compilation, targeted regression and subsequent rendered runs are separate evidence, not a second full-suite run. The later portrait correction changes only HUD presentation; it compiled successfully and passed its final rendered check. No additional full native rerun is claimed for that layout-only change.

## Native coverage

The full report contains the individual test names and results. Relevant checks include:

- `ProjectRogue.Divinity.PanEligibilityQualityAndStableCatalog`: stable catalog positions, ninth-school gifts, quality/rank descriptions, support prerequisites and legendary eligibility.
- `ProjectRogue.Pan.PrimaryRangeGeometryFlightAndCadence`: primary reach, ranged flight, melee geometry, safety caps and attack cadence. Primary range remains independent of chain-jump search distance and camera zoom.
- `ProjectRogue.Pan.AlphaPackMixedArmyLeadershipAndAttribution`: maintained wolves, marked leadership, shared army capacity, mixed formations and damage attribution.
- `ProjectRogue.Pan.FixedAuraVinesIndependentStonesAndLifecycle`: growing Bird Swarm, aimed Thornlash, independent Stone Ward recovery, control resistance and runtime lifecycle behavior.
- `ProjectRogue.Progression.PrimaryRangeAndWolfBuildChoices`, `PermanentStatAggregation` and `FourConnectedSixtyNodeTrees`: additive range aggregation, legitimate prerequisite purchases, exclusive keystone alternatives and all four 60-node trees.
- `ProjectRogue.World.ShrineRaritySpacingAndOfferDiversity` and `ShrineRewardsCostsRefreshAndConsumption`: natural placement, four offerings, costs, timed effects and refresh/consumption behavior.
- Progression durability, equipment transactions, forge protection, loot compatibility and duplicate-reward tests, including `VersionSixValidationAndDurability` and `WolfExtendsVersionSixWithoutReset`.
- Existing combat, streaming/rebasing, animation, scenery lifetime, HUD health bars, reward collection, encounter and pooled VFX regressions.

The range changes retain existing talent IDs and purchases. The saved `StyxWolf.LonePredator` ID now presents Colossus Fang: a primary-range bonus and a slower attack-speed tradeoff, with up to 40 extra degrees of sweep subject to the 178-degree maximum. No save reset is part of this milestone.

## Rendered coverage and visual review

The standard audit uses real runtime APIs and screen-coordinate hitbox dispatch with explicit transient fixtures. Its checks cover:

- All four character portraits and full, partial and low health/dodge states; partial recharge follows real dodge use.
- An actual nearby shrine, accepting its fourth offering, revisiting after streaming, consumed-state visibility and rejection of repeated rewards.
- Bird Swarm radius growth, live effect size matching the damage area, one independently spent/reformed stone, and developed Thornlash frames.
- Wolves, one marked alpha, skeletons and ghosts in the same bounded summon pool without requiring kills to establish their formations.
- Titan's Reach acquired through the normal offered-gift action and an actual extended spear strike with damage attribution.
- Eligible Pan gift cards, all eight Pan overview entries, ninth-school navigation and returning to the same run state.
- Four sampled natural-shrine panels, plus the introductory offering panel; the report verifies rendered margin coverage for all sixteen shrine rewards.
- Loaded imported art/fonts, text staying within supplied bounds, active reading scale, viewport fit and fresh screenshot files.

Earlier `Standard-01` and `Reading135-01` overview/shrine captures were independently inspected with the image viewer: four standard overview pages, eight larger-text overview pages and four shrine pages at each scale. No clipping, hidden controls or border collisions were found. The 135% overview uses one power per page, keeping the longer Thornlash and Wild Concord descriptions readable. Displayed Thornlash normal/elite/boss slow strength and duration, Alpha statistics, and Stone Ward recovery matched the current formulas. This independent visual review predates the final contrast change; the subsequent successful reading-scale result is tracked separately above.

Artwork sources, alpha handling and import destinations are described in [ArtSource/Pan/README.md](../ArtSource/Pan/README.md). Original PNGs are kept whole; measured frame metadata supplies the wolf animation bounds and anchors. Assets live under `/Game/Art/Pan`, with `/Game/Art/Animations/DA_AlphaWolf` providing the summon animation profile.

The user's final portrait clarification adds each character's existing painted tree backdrop inside the gold combat-portrait frame. The wolf HUD view samples source rectangle `(790,650)–(1235,1221)` to center its head and shoulders rather than the sword. These are HUD sampling/composition changes; the original portrait PNG remains unchanged. The final `Portrait-03` run passed; the actual wolf, Hecate and Atalanta HUD captures were inspected and show a painted inset with no floor leakage. The wolf's head and shoulders fill the central frame.

The final contrast captures were also inspected: Bird Swarm grows visibly between ranks, two reformed stones occupy distinct live orbit positions, and developed vines coexist with the mixed wolf/skeleton/ghost formation. User effect strength and transparency remain effective.

## Save preservation

The current schema remains version 6 and the current profile remains `ProjectRogue_Profile_02`. Existing school, power, character, talent and gear identities are preserved. Primary attack range is appended to the affix catalog; existing saved items and pending forge decisions remain valid.

The standard audit explicitly confirms ordinary player-profile loading was bypassed and each character/reward fixture stayed in a transient profile. It takes read-only snapshots and compares existing files byte for byte at completion. Its report confirms preservation of:

- The project's `Saved/SaveGames/ProjectRogue_Profile_02.sav` and editor preferences.
- The existing packaged build's `ProjectRogue_Profile_01.sav`, `ProjectRogue_Profile_02.sav`, `ProjectRogue_Profile_02_v5_backup.sav` and Windows preferences.

It also checks that previously absent protected profile, backup and preference files were not created. `Reading135-02` and `Wayfarer/Pan-Regression` each independently report the same six existing protected files preserved byte for byte.

The closing independent SHA-256 check, after `Portrait-03` and before ordinary launch, matches the saved baseline exactly: `ProjectRogue_Profile_02.sav`, 65,650 bytes, `B582DAC5935759442827351B8315B09C41A09F27E9884DDE8AA17BF4B4C2F736`.

The existing `Releases/ChroniclesOfStyx-Windows-Playtest-2026-09-11.zip` also matches its original length and SHA-256: 439,278,747 bytes, `0AA4DB4C618D892054217F6C6BF6C4AAD302D8DA4F9756D90CB77AB37841E5DB`. No distributable was rebuilt.

The regular game was reopened without audit or unattended flags using the ordinary saved profile. Its rendered sanctuary shows the user's wolf character. The actual game window was activated and visually inspected; it remains open for the user. Launch log: [Play-Pan.log](../Saved/Logs/Play-Pan.log), engine initialized `2026.09.12-01.29.45` UTC.

## Limits

These are automated native and rendered behavior checks. The Pan audit seeds powers/builds, health and encounter state for deterministic presentation, and deliberately controls simulation time. It is not a normal-progression balance run or a human playtest. The reported short run duration is not a performance benchmark.

No claim is made here about long-run class balance, natural legendary acquisition frequency, the relative strength of every legal talent/gear combination, or sustained performance across all hardware. Existing historical balance reports describe earlier builds and cannot establish Pan's balance.
