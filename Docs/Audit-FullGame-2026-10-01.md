# Full-game audit — October 1, 2026

Audit of the current working tree after the Causeway refinement. Gameplay fixes are outside this audit; new regression tests preserve the intended behavior so the findings can be fixed and checked separately. Existing unrelated changes and live player profiles are preserved.

**Fix follow-up:** The subsequent fix pass resolves the confirmed gameplay findings, descriptions, stale tests, migration oracle and compiler warning. Dense-lightning stress samples now complete under the unchanged time limit. The final combined result is 320 passing tests after a targeted formation correction; see [audit-fix validation](Validation-AuditFixes-2026-10-01.md) and [upcoming patch notes](PatchNotes-AuditFixes.md). The original findings and measurements below remain the historical audit record.

## Evidence and scope

- Existing automated suite: `Saved/Validation/MourningCauseway/Runs/FullGameAudit20261001Native01` — **311 tests completed: 300 clean passes, 4 passes with warnings, 7 failures, none left pending**. Four warning-bearing passes contain the editor's timed-out external connectivity probe; their gameplay assertions passed. The optional copied-profile audit has a successful no-input skip in this broad run and was therefore also run separately with actual historical fixtures.
- Read-only asset audit: `Saved/Validation/FullGameAudit-20261001/AssetAudit.json`. All **295 assets loaded**, with no invalid declared animation grid, clip or frame bounds. Three non-nearest textures belong to the explicitly historical illustrated `ArtPreview` studies, not the production pixel-art roster.
- Source baseline: `Saved/Validation/FullGameAudit-20261001/SourceHashes.json`; base commit `3f559acf468953a3e95836a346412b496d9f8844` plus the uncommitted Causeway refinement.
- Static reference scan: `Saved/Validation/FullGameAudit-20261001/AssetReferenceScan.json`. Apparent unresolved entries are directory declarations or formatted asset-name prefixes; these are not counted as missing assets.
- Source review covered powers, Evolutions, summons, projectiles, attack cadence, all three maps, encounter admission, formations, terrain movement and rebasing, pickups and XP consolidation, save migrations, run receipts, achievements, forge transactions, salvage protection, choice eligibility, overview navigation, audio scheduling and settings.

## Confirmed findings

The focused run `Saved/Validation/FullGameAudit-20261001/Regressions01/Report/index.json` reproduced **all six intended-behavior regressions** below. All their setup/control assertions passed. The same run passed the corrected native save-migration/reload test and reproduced the remaining three stale baseline tests. Its overall count is one pass and nine failures: six newly demonstrated defects plus three old test-expectation failures. The test sources are `RogueFullAuditCombatTests.cpp`, `RogueFullAuditProgressionTests.cpp` and `RogueFullAuditWorldTests.cpp`.

### F1 — P2: High attack speed overwrites delayed Echoes (two paths)

Ordinary summons store a single pending Echo and reset its 0.2-second delay on every attack. With an attainable attack period below 0.2 seconds, subsequent attacks continually replace it before delivery. Ranged basic attacks have the same single-pending-copy problem. Faster investment can therefore remove an earned damage effect.

Relevant production paths: `RogueSummon.cpp` delayed attack state and `RogueHero.cpp` ranged `PendingWeaponEcho` state. The new `RogueFullAuditCombatTests.cpp` uses real upgrade purchases and public actor ticks to compare actual damage and count root/Echo projectiles.

Measured reproductions: a Rare bow build reached a 0.133294-second interval and released **18 root arrows, zero Echo arrows**. A Unique Asphodel Legion build reached a 0.153062-second interval and dealt **2256.680 damage with or without Echo enabled**. Both trials used 2.5 seconds of public actor ticks. Preserve one captured, non-recursive delayed Echo per eligible root when fixing this; the ranged and ordinary-summon storage paths both need coverage.

### F2 — P2: Revisited Power Scrolls can lose paid locks (two paths)

`RoguePowerChoices.cpp` restores a cached scroll draft and returns before carrying held offers. A player can open and leave scroll B, lock a distinct offer on A while choosing another power, then revisit B and receive its old choices without the reservation.

A second route restores an old draft generation. `RogueBlessingChoices.cpp` computes the lock's expiry from that old value, so a newly purchased reservation can already be expired when the next fresh scroll opens. These are separate reproductions of the same player-facing loss of a paid lock.

Both deterministic tests failed only their final promised-reservation assertion. The fix needs to reconcile cached drafts with current reservations and use a source-wide monotonic lifetime for new locks, while preserving the original draft's choices and randomness where possible.

### F3 — P2: Causeway procession columns can stall at real gaps

The procession advances along fixed lanes, but `RogueEnemyFormations.cpp` only attempts a detour when the current movement step exceeds one unit. Its 15.625-unit-per-second speed produces a 0.2604-unit step at 60 Hz. Outer columns approaching the authored broken coping can stop permanently while the middle advances, leaving unintended holes in the formation.

The new reproduction spawns the actual scheduled procession on the actual Causeway terrain, then compares an outer slot with a center control over 240 simulated seconds.

The native reproduction passed floor-safety and center-progress checks but failed the outer slot's gap crossing. A detour decision must not depend on a per-frame distance threshold that disables it at ordinary frame rates.

### F4 — P2: Remote stationary Idols can consume all ambient spawn capacity

Mourning Idols neither walk nor qualify for pursuit relocation. Living distant enemies are retained and still consume the ordinary population budget. If a player travels and kills pursuers while leaving rooted Idols behind, those remote actors can occupy the whole cap and block new local mobile reinforcements.

This is a saturated-state pacing risk, not a claim that every ordinary run reaches saturation. Scheduled encounters have separate admission rules; this finding concerns ordinary reinforcements.

The native reproduction filled the real late-run ordinary allowance with **648 distant rooted Idols**, verified that they remain stationary and cannot relocate, ran normal cleanup/admission, and received **no mobile reinforcement**. Fix rooted enemy residency or population accounting without awarding kills, duplicating rewards, or making scheduled events dependent on clearing them.

### F5 — P3: Some choice and item descriptions promise the wrong effect

- The Power Scroll lock control says “next level” although reservations are separated by choice source and belong to the next Power Scroll (`RogueBlessingControls.cpp:89,140`).
- Artemis' Last Light still describes two extra arrows and an eleven-arrow limit, while the current weapon path uses one delayed 70% Echo (`RogueProgression.cpp:1779`).

## Existing test maintenance

The isolated rerun in `Saved/Validation/FullGameAudit-20261001/LegacyAndMigration` reproduced three combat failures with stale expectations:

1. `CasterBlinkHexAndRelicEffects`: expected Dawn direct/nova damage, Styx bleed and Hecate pulse omit the current character basic-damage multiplier. Artemis' simultaneous extra arrows were replaced by a delayed Echo.
2. `MeleeGeometryAndStatMappings`: compares the fixed Echo delay with the root attack interval and expects three strikes where the current one-Echo rule allows two.
3. `MeleeReleaseCadenceTerrainAndAttribution`: expects an old immediate Static Field hit. The current moving core first pulses after 0.35 seconds and uses a different base damage. Source review found Earthsplitter still modifies basic attack damage only.

Three additional baseline failures have the same test-maintenance classification:

4. `VisualEventsPreservePowerDamageAndCooldown`: expects the former 50-damage Thunderbolt; current base 300 times the independent-power multiplier 1.5 deals 450. The target correctly stays at 50 Life through the subsequent visual-only and cooldown probes.
5. `HecateItemEffects`: expects the former 20% Choir copy (132 combined damage in this fixture). Current 50% Echo plus the same curse produces 165. Cooldown and source-attribution assertions passed.
6. `KeianaItemEffects`: injects enemy-hit packets directly, bypassing the actual sword-root trigger now responsible for Gravetide's every-third-attack Echo, and checks the old delayed item-cut storage. Current behavior is scheduled by the hero's melee followup path.

The optional historical `CopiedProfileMigrationAudit` also fails its old comparison. It independently migrates legacy quest state to create an expected result, generating different random board seeds from the actual migration. It repeats that comparison after reload. Its `reloadExact=false` therefore does not itself demonstrate persistence loss. All four inputs independently retain exact account/character data and backup bytes. A new audit regression compares the actual first migration with its own reload instead.

That corrected test **passed all four copied profiles (versions 6, 8, 9 and 10)**, retaining respectively 29, 68, 160 and 267 item records, account currency, character data, sixteen migrated quest boards and dealer state across native reload. Exact original bytes and hashes remained unchanged. The test used isolated random save slots. No save-corruption finding was demonstrated.

These findings identify test maintenance as well as game defects. No gameplay was altered to satisfy an obsolete assertion.

## Dense lightning stress result

The default `MaxDamageAudit` ran six samples. Four completed; `Thunderbolt.StormSovereign.Potency.durable250` and `Thunderbolt.Thunderhead.Potency.durable250` exceeded the default 120-second per-case wall limit. Their original results remain under the baseline run's `User/Saved/Validation/EvolutionMaxDamage/20261001-231546` directory.

Storm Sovereign reached 28.383 of its intended 30 measured seconds after a five-second warmup. It retained 263 peak actors and one projectile, with almost the same delivered contacts per cast as its successful 100-target sample. The chain expansion has explicit generation, child and target bounds; no runaway recursive expansion was observed. A fresh-process repeat in `Saved/Validation/FullGameAudit-20261001/StormIsolated` **passed the unchanged limit at 118.14 seconds**, completing all five warmup and thirty measured seconds. The timeout is not deterministic in isolation, but the remaining headroom is small. Thunderhead was not separately repeated.

Production optimization candidates in `RoguePowerAscensionRuntime.cpp` include repeated full-registry target scans, linear `AddUnique` within candidate collection, repeated sorting, and scanning all enemies for single-target beam delivery across active frames. The fixture also manually ticks enemies and records detailed damage observations. Its elapsed-loop timings do not isolate the cost of those components or establish live-game FPS. Treat the timeout as an unresolved stress/performance finding, not a stale expected-damage assertion.

The separate 348-case before/after Evolution comparison passed. The six maximum-investment samples are **not** a new execution of the exhaustive 696-case maximum-damage matrix.

## Deliverables and preservation

- Machine-readable summary: `Saved/Validation/FullGameAudit-20261001/Summary.json`.
- Regression editor build: `Saved/Validation/FullGameAudit-20261001/BuildRegression.log` — succeeded. It repeats the existing optional art-preview `Top` compiler warning; no new compile failure occurred.
- The baseline source fingerprint changed only for the single save-test friend declaration in `RogueProgression.h`. The three new regression files and this report are audit additions. No gameplay fix, balance change, asset edit, package, commit or publication was performed.
- The six new intended-behavior tests currently fail deliberately because their underlying bugs remain. They provide acceptance checks for the next fix pass; they must not be weakened to make the audit green.

## Limits

Automation and source review cannot establish that the entire game is bug-free. This audit does not replace a human playtest, a complete expedition with every build, a GPU/performance comparison, listening to live audio, or a shipping-package smoke test. Earlier Causeway refinement evidence includes 94 rendered captures at two resolutions; those are existing evidence, not newly repeated full-game render tests. No playable package is launched or published by this audit.
