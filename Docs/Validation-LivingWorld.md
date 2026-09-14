# Living-world verification checkpoint

Historical results for Project Rogue on Unreal Engine **5.8.2**, recorded on **11 September 2026 UTC** (10 September locally). This checkpoint covers the Fallen Hoplite, 66 permanent talents, version 3 character/account saves, animated combat, persistent individual XP, magnets, hearts and the original three world interactions. It predates playable Hecate, named relics, crafting and authored trials. It does not certify the later milestone.

## Recorded results

| Check | Historical evidence |
| --- | --- |
| Native suite | **19 passed, 0 failed, 0 warnings**, report created 03:53:48 UTC |
| Follow-up world suite | **5 passed, 0 failed, 0 warnings**, report created 03:57:02 UTC |
| Editor target | `Saved/Logs/Build-LivingWorldFinal.log` records `Result: Succeeded` |
| Editor-hosted rendered smoke | **50 PASS entries, 0 FAIL entries**, completed 03:59:16 UTC, requested exit status 0 |
| Packaged rendered smoke | **50 PASS entries, 0 FAIL entries**, completed 04:09:33 UTC, requested exit status 0 |
| Terrain bounds | 100 distant stream changes; maximum **618 active pieces and 618 registered meshes**, with 25 active chunks |
| Actual legacy-profile copy | **110 items, 6 obols, 1,015 invested talent obols** preserved during isolated v2-to-v3 migration |
| Normal-rule bot simulations | Three fresh-character defeats; one victory using only rewards earned from those three attempts |

The native reports are [AutomationLivingWorld/index.json](../Saved/Validation/AutomationLivingWorld/index.json) and [AutomationWorldFinal/index.json](../Saved/Validation/AutomationWorldFinal/index.json). Their corresponding logs have the same names under `Saved/Logs`. The five world tests are a follow-up subset, **not five additional distinct tests** on top of the 19.

The 19-test report covers two audio tests, four combat tests, eight progression tests and five world tests. Coverage includes every XP sound event completing through overlapping playback, animation states and attack release timing, swept collision, weapon/boon effects, run rewards and reset, 16,000 loot rolls, affix compatibility, stat stacking, talent prerequisites and exclusive keystones, historical purchase refunds, separate character builds, save/reload and duplicate rewards. Migration fixtures include old saves whose Version property was omitted by Unreal's default-value serialization.

The five world tests are `MagnetLedgerTravelPauseAndHearts`, `OffersCostsPersistenceAndReset`, `RareGearAndConsumableDrops`, `SanctuaryInteractionsAndRunTransitions`, and `StreamingDeterminismBoundsAndRebasing`. They cover individual XP conservation across travel, unloading, rebasing and paused level choices; global magnet collection without claiming future drops; full-health heart preservation; disclosed interaction costs and one-use rewards; bounded terrain with deterministic geometry/collision on return; and sanctuary/run transitions.

## Rendered smoke and performance samples

The retained logs are [SmokeLivingWorld.log](../Saved/Logs/SmokeLivingWorld.log) and [PackagedLivingWorldSmoke.log](../Saved/Logs/PackagedLivingWorldSmoke.log). Both contain exactly 50 successful checks and no failed checks. Their final completion and exit-status lines identify the historical runs even after the reusable report folders are overwritten.

Both runs used **1600 × 900 viewport and render-target resolution**, an **Intel Core i9-10850K**, and an **NVIDIA GeForce RTX 3090**.

| Sample | Frames | Enemy range | Mean frame | Mean FPS | 95th percentile |
| --- | ---: | ---: | ---: | ---: | ---: |
| Editor-hosted game | 2,921 | 143–180 | 6.086 ms | 164.3 | 7.721 ms |
| Packaged game | 2,141 | 144–180 | 8.425 ms | 118.7 | 9.633 ms |

The 50 checks include sanctuary arrival, movement, damage and stamina dodge, upgrades and pause/resume, enemy archetypes, forced boss victory, rewards/reset, three weapons, long-distance streaming/rebasing, adjustable zoom, equipped-item salvage protection, actual animation-profile resolution, the expanded talent graph, hundreds of distant magnet shards arriving across level choices, every shard reaching and completing the audio mixer, and opening the treasure interaction panel.

These are **scripted stress samples**, with automated movement, replenished health, forced upgrade coverage and an accelerated boss transition. They do not establish ordinary-run difficulty, a human-played victory, stable performance on another machine, or clean-machine packaging compatibility. Timing figures describe these particular workloads rather than a promised frame rate.

Known visual limitation at this checkpoint: part of the **Warden's effect was clipped**. The passing behavior and frame-release tests did not establish that every pose and effect was visually complete. Later art changes must be assessed separately rather than retroactively treating this checkpoint as visually flawless.

`Saved/Validation/SmokeReport.txt` and `Packaged/Windows/ProjectRogue/Saved/Validation/SmokeReport.txt` held these measurements when this archive was written. Those paths and their adjacent screenshots are reusable output locations; later runs can replace them. The table and dated logs above preserve this checkpoint's results.

## Normal-rule simulation evidence

The final [Balance/Report.json](../Saved/Validation/Balance/Report.json), last written **04:03:03 UTC**, records the following four attempts. All use seed **131071** and fixed simulation steps of **0.016667 seconds**. Game time advances through normal ticks faster than wall-clock time; the encounter timer is not skipped.

| Build | Outcome | Game seconds | Level | Kills | Gear collected | Obols awarded | Dodges | Boon choices | Peak enemies |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Fresh spear | Defeat | 429.273 | 21 | 594 | 6 | 155 | 181 | 20 | 118 |
| Fresh bow | Defeat | 506.037 | 23 | 729 | 10 | 185 | 228 | 22 | 133 |
| Fresh staff | Defeat | 570.422 | 31 | 1,130 | 18 | 281 | 295 | 30 | 59 |
| Staff using rewards earned across the three starter runs | Victory | 970.640 | 59 | 3,812 | 55 | 945 | 601 | 35 | 119 |

The fourth scenario is explicitly named `earned_after_three_starter_runs`. It entered the run with **36 unspent obols**, using equipment and talents purchased with the earlier attempts' legitimate rewards. The Warden first appeared at **900.008 game seconds** and reached zero health. Its currency evidence is the ordinary run-end log: `obols=945`, `loot=55`, `awarded=1`.

Minimum health was zero in each starter defeat and **93.338** in the earned-build victory. Sampled health loss was **164.538 / 176.505 / 277.399 / 324.033**, respectively. These loss totals are lower bounds when healing and damage occur in the same sampled frame. Wall times were **65.373 / 78.138 / 58.625 / 99.759 seconds**; they are simulation execution times, not rendered performance benchmarks.

The [simulation-method note](../ArtSource/Animations/BalanceValidation.md) explains the opt-in unattended bot, isolated profiles, actual offered boon choices, ordinary movement and stamina limits. This driver does **not** override health, damage, character stats, elapsed run time or the 900-second Warden threshold. Its pooled fourth attempt must not be described as a fresh starter victory. One seed and one attempt per starting weapon are insufficient to establish broad balance or player experience; no human playtest is claimed.

The final report supersedes `Report-before-currency-fix.json` and `03-Staff-before-currency-fix.json`. The earlier currency figures are not used in this checkpoint. The balance report path is also reusable; the final values are preserved above.

## Actual v2 save preservation

`AutomationLivingWorld.log` at **03:53:41 UTC** records: `Real v2 backup migrated in isolation: 110 items retained, 6 obols, 1015 invested obols`.

The input was the expressly backed-up player file [ProjectRogue_Profile_01_v2.sav](../Saved/Backups/BeforeLivingWorld/ProjectRogue_Profile_01_v2.sav), **98,743 bytes**. Its verified SHA-256 is:

```text
83C73C9D3BF29A503499CA8E6135DF8BF41ACC16B7672C9B0959F74BE8CB23AC
```

The regression read those bytes without changing the backup, copied them into a unique temporary save slot, migrated that copy, and verified unchanged item identities/content, equipment references, bank, old talent ownership, exact historical paid investment, and rewarded-run identities. It verified a byte-exact v2 backup before rewriting the temporary slot and checked that a second load did not grant duplicate starter weapons.

This is evidence about the historical isolated copy, **not a claim about the player's current inventory or balance**. Later ordinary play changes the current profile. The native, smoke, balance and unattended test paths were isolated from normal player-profile persistence; the migration fixture used an approved backup rather than the active save.

The earlier sanctuary/weapons expansion is archived separately in [Validation-Expansion.md](Validation-Expansion.md). Current-milestone verification belongs in [Validation.md](Validation.md).
