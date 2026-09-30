# Experience crystals and world-site visibility

## Ashen Dunes integration

The new ordinary enemies use the existing ordinary crystal distribution, its
four champion kinds use the elite distribution, and Talos uses the final-boss
distribution. Values in the tables below are raw crystal amounts: actual
ordinary run XP still applies the 0.75 multiplier introduced in 0.20.3, then
character/quest multipliers and fractional carry. Permanent character XP is
separate. The desert adds eight finite discovery destinations described in
[The Ashen Dunes](AshenDunes.md); they do not add extra Power Scroll opportunities.

## Experience tiers

Enemy kills roll one crystal using `RogueExperience::RollAmount`. A dedicated `ExperienceRandom` stream is seeded from the run seed, independently from the item and boon random stream. Crystal values are positive integers and remain individual ledger records; they are never merged or rounded to a tier during collection.

| Crystal | XP | Ordinary kill | Elite kill | Final Warden |
| --- | ---: | ---: | ---: | ---: |
| Styx Glimmer, cyan | 1 | 95.40% | 0% | 0% |
| Azure Shard, blue | 3 | 4.00% | 10% | 0% |
| Violet Cluster, violet | 8 | 0.55% | 69% | 0% |
| Amber Prism, amber | 25 | 0.05% | 19% | 65% |
| Crimson Nexus, crimson | 75 | 0% | 2% | 35% |

Ordinary kills average **1.1305 XP**, an intentional 13.05% increase from one. Elite kills average **12.07 XP**, almost unchanged from twelve. The existing XP thresholds, fractional XP-bonus accumulator, and level-choice pauses are retained. For scale, 1,500 ordinary kills previously supplied 1,500 base XP; their new expectation is 1,695.75, approximately two additional levels at that point in the current threshold curve, before bonuses or world rewards. Actual counts vary by run.

Final Warden rolls average 42.5 XP. Its defeat starts a safe collection window: hostile actors are retired, ambient spawning stops, and only the Warden's final crystal is automatically attracted. The crystal arrives through the normal ledger/physical pickup path and can open ordinary level-up choices. Victory waits for that crystal to arrive, at least three seconds of active collection time, and completion of any pending choices. Combat run time stops at the killing blow so the window does not inflate survival rewards. Other distant XP is not silently swept up. These crystals advance run level. Permanent character progression is separately awarded from run participation, kills, completed trials and victory; see `CharacterProgression.md`.

All five tiers now share one small crystal silhouette and one size; only their cyan, blue, violet, amber or crimson tint identifies the value. `T_ExperienceCrystals` remains the unchanged original transparent 1536×1024 image under `/Game/Art/Pursuit`. Every tier samples the first crystal's measured rectangle `(48,316)–(209,703)`. The imported sprite is 40 world units high and approximately 16.64 units wide, preserving that rectangle's proportions; its subdued ground halo is 28 units across. The tier definitions share nominal width 35 and height 40, but the imported renderer derives its width from the source aspect ratio.

`M_ExperienceCrystal` converts the sampled RGB to luminance and multiplies it by the tier tint while preserving the original alpha. This changes colors without editing the source PNG or selecting a different crystal shape. If the texture or material is unavailable, every tier uses the same original padded 84×96 XP sprite with its tier tint. Legacy world rewards with other values retain their exact XP; only their color uses the nearest lower tier. This visual revision changes no XP values, drop weights or collection behavior.

Magnet collection, remote record virtualization, actor caps and world-origin shifts are unchanged. Each arriving crystal produces one pickup sound event, regardless of XP value. A seventy-five-point crystal is one event, not seventy-five sounds. Collection still claims a record before awarding XP so the resulting choice screen cannot duplicate it.

## World sites

The previously suspected `SetVisibility(false)` before `SetArt` is not itself a bug: `SetArt` explicitly restores visibility when a texture exists. The rendered far-site gallery reproduced an actual disappearance during world rebasing: CPU actor positions updated, but stationary render proxies remained at the old coordinates. The manual per-actor shift now calls `ApplyWorldOffset` with `bWorldShift=false`, which sends the required render-transform updates. This path does not perform the engine-wide render-scene shift assumed by `true`. Gameplay bookkeeping in the actor overrides remains intact.

Concrete robustness fixes:

- A non-treasure site uses its imported body only when both its texture and dynamic material are available. Otherwise its existing legacy body is shown, leaving a recognizable object rather than only a ground halo.
- Consumed and failed site bodies retain more contrast against the dark floor. Animated flames retain explicit opacity while their brightness signals the used state. Used sites remain noninteractive.
- Streamed site refresh now replaces actors already being destroyed, without waiting for their weak pointers to expire. Reconstructed sites retain the expedition ledger's consumed/outcome state.
- Every refresh reconciles the body/animation visibility. `GetVisualDiagnostic` reports the site state, chosen body, texture, material and flame visibility for rendered validation.

## Verification coverage

`ProjectRogue.Progression.ExperienceTierDistribution` checks exact expected XP, tier ordering, distinct colors, identical source rectangles and sizes, repeated seeded rolls, and 200,000 samples each for ordinary, elite and Warden distributions.

The existing real-world 500-record magnet regression now exercises every XP tier, including seventy-five-point crystals, with distant virtualization, origin rebasing, pause/level-choice handling, capped concurrent flights, exact XP conservation and one requested pickup sound per crystal.

`ProjectRogue.World.TargetedFinalCrystalCollection` checks the Warden's targeted collection API with a real remote top-tier crystal: only the requested record flies in, it awards its full value once, exactly one pickup sound is requested, and unrelated distant XP remains in the ledger. Encounter tests cover the surrounding safe-victory flow.

`ProjectRogue.Refinement.WorldSiteBodyVisibilityAndFallback` checks all seven site kinds while fresh, used, completed, failed and reconstructed. It covers missing texture/material fallback, restored art, garbage collection, and world-origin movement. The real streamed interaction regression additionally destroys and recreates a fresh shrine, uses its blessing, unloads its terrain, and verifies the consumed shrine's visible body on return.

The earlier pursuit verification showed all seven site kinds in fresh/used/failed states after rebasing at normal and enlarged text sizes, with passing native tests; see [Validation-Pursuit.md](Validation-Pursuit.md). Those historical results predate the smaller, identical-shape XP revision. The audit waits for asynchronous editor texture compilation before asserting exact imported/runtime dimensions and texture bindings, and validates Treasure's separate Loot atlas path. Human balance feedback remains outstanding.
