# Passage refinement — validation and balance method

This pass responds to run `67F6774244F0F6EC7BACABAC8FB7C36B` from
0.25.1-refinement. The report records 42,491,661 actual enemy Life removed:
Bird Swarm 35,079,923 and Stone Ward 4,554,307, together 93.26%. It does not
record selected major Evolutions, acquisition times or purchase order.

## Changes

- Bidirectional, streamed infinite Causeway, retaining the authored central
  discoveries, diagonal camera and thirty-minute Aeacus arrival. Outer courts
  repeat at 6,144-unit intervals; reward identities do not repeat.
- Ordinary Mourning Idols walk/reposition between committed attacks. Real
  Burial Anchors and Eclipse Conductors remain planted and owner-bound.
- Spark counts are 0/1/2 across Chapters I/II/III. Dunes destinations are
  21–27 chunks away (32,256–41,472 units); Causeway destinations are ±36,864,
  2.67 times the old distance. Five guardians must actually die per reward.
  Guards use separate population reservations, preserve casualties/health,
  and physically return home when lured away.
- Bird damage is multiplied by 0.80 and Stone damage by 0.75 once at the
  shared parent scaling point. Both families earn 0.09 instead of 0.18
  cadence investment per quality-weighted improvement. Initial acquisition
  still grants no cadence investment; every later improvement remains useful.
  Base attacks and transformed attacks share the family correction, preserving
  Evolution behavior and avoiding a transformed power weaker than its parent
  solely because only the transformation was nerfed.
- Enemy Life and shields use an additional spawn-time multiplier
  `1 + lateGain × progress^1.5`, with lateGain 0.60/0.85/1.20 for Chapters I/II/III.
  Progress is elapsed chapter time clamped to 0–1. Existing stage, map and
  challenge factors remain. Movement/contact retain the original difficulty
  input; existing actors never heal or rescale as the clock advances. Boss
  phase floors use their scaled maximum Life. Revived enemies spawn once at
  current scaling and return at half that Life. Temporary destructible
  anchors/conductors retain their explicit short-lived encounter Life budget.
- Detached playtest reports now record actual branch identities, acquisition
  and Evolution times, all committed improvements, one-minute actual damage
  windows and first-damaging-hit-to-defeat boss durations. Repeatable ranks
  have no false maximum label. Windows include in-flight attacks crossing the
  transformation time and are not isolated branch-only DPS.

## Comparison method

`Scripts/run_passage_balance.ps1` runs paired tests on one executable using
development-only legacy switches. Packaged gameplay cannot enable those
switches. Power-only measurements retain old enemy Life. Separate reported
loadout runs measure baseline, health-only, power-only and combined changes.

Neutral fixtures retain the existing maximum-investment policy (five purchases
for uncapped tracks) and finite early/mid/late budgets of 3/8/16 improvements.
Sparse, moving boss, mortal packs, approaching crowds and durable 250-target
crowds separate per-victim strength from coverage and supply-limited damage.
Both specializations enter the max comparison; a second seed repeats the
sparse/durable outliers. Actual Life removed and overkill remain separate.

The reported Keiana fixture restores all 58 listed owned entries, 23 talents,
nine equipped items and seven Lunar Volley purchases from the text report.
Current item bases supply hidden base values; affix rolls use reported values.
Legal purchases reproduce final ranks/rarities with documented synthetic
prior-run mastery receipts. Historical draft order and intermediate rarity
promotions remain unknown. Base and both Bird/Stone Evolutions are independent
alternatives, not claims about which two branches the player selected.
The fixture uses Chapter III enemies at 27:30 and Aeacus at 30:00. Boss attacks
are suppressed and final-phase damage gates precompleted for measurement;
this does not establish boss survival or whole-run difficulty.

All 58 branches are reviewed against retained prior evidence in
`Passage-EvolutionCoverage.md`; the existing all-branch controlled regression
also exercises both branches. This pass does not claim a new exhaustive
max-build matrix for unaffected families.

## Research basis

Historical developer guidance supports measuring time pressure independently
from player damage, rather than copying another game's coefficients:

- Halls of Torment's December 2023 update moved Agony to timed progression
  (one level per five minutes), removing decay:
  https://steamcommunity.com/games/2218750/announcements/detail/7600451356797340593
- Its October 2024 update reduced very-late Life growth from 1.2 to 1.12 and
  introduced defense because huge Life values amplified some damage mechanics:
  https://steamcommunity.com/games/2218750/announcements/detail/7011632974053767752
- Vampire Survivors 1.0 described separate timed Inverse Life growth and
  Endless-cycle changes to health/density/damage:
  https://store.steampowered.com/news/app/1794680/view/6186282400405707303

These are historical design examples, not assertions about their latest live
balance. Our coefficients are an initial controlled refinement, requiring
human pacing feedback after the automated checks.

## Effective enemy Life — arithmetic projection

These are spawn-time maximum Life calculations, **not newly measured combat
results**. Each chapter keeps one ordinary archetype unchanged across its
start, midpoint and end rows. Default difficulty means `EnemyHealthMultiplier`
and the challenge Life multiplier are both 1; no late Dunes variant is applied.
"Old" retains every existing stage/map factor and disables only this pass's
new Life growth. Values are rounded to two decimals; they describe the Life
pool, without treating resistance, directional guards or boss phase gates as
extra Life. Ordinary end rows evaluate the formula at the chapter boundary,
not a promise that this archetype spawns at that exact instant. Boss rows use
the actual final-boss archetypes at their scheduled, on-time arrival.

| Chapter | Archetype (catalog base Life) | Chapter time | Old effective Life | New effective Life | New / old |
| --- | --- | --- | ---: | ---: | ---: |
| I · Shores of Styx | Shade (30) | 0:00 · start | 43.50 | 43.50 | 1.0000× |
| I · Shores of Styx | Shade (30) | 7:30 · midpoint | 85.04 | 103.08 | 1.2121× |
| I · Shores of Styx | Shade (30) | 15:00 · end | 135.92 | 217.48 | 1.6000× |
| I · Shores of Styx | Stygian Warden (27,000) | 15:00 · boss arrival | 193,153.85 | 309,046.15 | 1.6000× |
| II · Ashen Dunes | Dune Hoplite (65) | 0:00 · start | 117.81 | 117.81 | 1.0000× |
| II · Ashen Dunes | Dune Hoplite (65) | 10:00 · midpoint | 262.56 | 341.46 | 1.3005× |
| II · Ashen Dunes | Dune Hoplite (65) | 20:00 · end | 471.20 | 871.72 | 1.8500× |
| II · Ashen Dunes | Talos, the Last Sentinel (33,000) | 20:00 · boss arrival | 236,076.92 | 436,742.31 | 1.8500× |
| III · Mourning Causeway | Oathbound Hoplite (72) | 0:00 · start | 151.38 | 151.38 | 1.0000× |
| III · Mourning Causeway | Oathbound Hoplite (72) | 15:00 · midpoint | 372.47 | 530.49 | 1.4243× |
| III · Mourning Causeway | Oathbound Hoplite (72) | 30:00 · end | 717.67 | 1,578.88 | 2.2000× |
| III · Mourning Causeway | Aeacus, Judge of the Dead (24,000) | 30:00 · boss arrival | 377,723.08 | 830,990.77 | 2.2000× |

For these normal chapter durations, let `p = elapsed / duration` at 0, 0.5 or 1.
The retained spawn scale is `S = 1 + 900p / 650`. Retained durability is
`D = 1.45 + 0.45p` for the three ordinary examples and `D = 3` for all three
final bosses. The retained map factor `M` is 1 on the Shores, `1.25 + 0.35p`
for ordinary Dunes enemies, 1 for Talos, and `1.45 + 0.75p` for every Causeway
example, including Aeacus. Thus `old Life = base × S × D × M` and
`new Life = old Life × (1 + lateGain × p^1.5)`, where `lateGain` is
0.60/0.85/1.20 for Chapters I/II/III. None of these examples reaches the
one-Life minimum clamp. A Dunes Armored Vanguard would separately multiply
the corresponding ordinary Hoplite pool by its existing 2× variant factor.

Production evidence: [spawn scale, base catalog and final-boss selection](../Source/ProjectRogue/RogueGameMode.cpp),
[Life initialization](../Source/ProjectRogue/RogueEnemy.cpp),
[stage durability](../Source/ProjectRogue/RogueEncounterDirector.cpp),
[chapter durations and ordinary Dunes factor](../Source/ProjectRogue/RogueMaps.h),
[Causeway base catalog](../Source/ProjectRogue/RogueCausewayCombat.cpp),
[Causeway map factor](../Source/ProjectRogue/RogueCausewaySchedule.h),
[new growth and legacy audit switch](../Source/ProjectRogue/RoguePassageBalance.h),
[default challenge factors](../Source/ProjectRogue/RogueSanctuaryUpgrades.h), and
[Dunes variant factor](../Source/ProjectRogue/RogueDunesCombat.cpp).
Live assertions and measured damage/defeat times belong to the Results below.

## Results

- Editor compilation succeeded in `Saved/Validation/PassageBalance-20261002/Build05.log`.
  The source and DLL SHA-256 manifests are retained beside that log. No playable
  ZIP was packaged or launched during this pass.
- The complete native suite (`PassageFull01`) exercised 321 tests: 311 passed,
  one passed with an unrelated engine HTTP connectivity warning, and nine failed
  on obsolete numerical expectations or an expired bat fixture. Eight tests
  now assert the explicitly changed Bird/Stone damage or chapter Life values
  without wider tolerances. The bat contact test uses a fresh live approach
  after the earlier wave has legitimately retired. All nine passed in
  `PassageCorrections01` (zero warnings/failures). All 321 test identities
  therefore have passing evidence; the broad suite was not needlessly repeated.
- `PassageFocused02`: 33 passed, no failures or warnings. Includes distant
  traversal/rebasing, finite discovery ledgers, Spark guards/payment, independent
  schedules, mobile Idols, report attribution and continued upgrade cadence.
- `PassageVisual02`: 270 automated checks, zero failures, 14 offscreen captures.
  Reviewed guarded chalices, former ends, distant courts/streamed joins,
  foreground health bars and the Idol's two walking positions. These are
  isolated fixtures, not a claimed full human playthrough.
- Builds 03 and 04 have identical production gameplay source. Their nine changed
  files are eight test-oracle/fixture files and the damage audit's zero-contact
  policy/metadata; `Build03To04Changes.json` records the comparison. The broad,
  focused and visual runs used Build03; corrected tests and subsequent paired
  trials use Build04. Per-run source snapshots taken during test edits are not
  substituted for these actual build manifests and DLL hashes.
- The earlier partial Build01/Build02 attempts exposed inconsistent enemy class
  layouts after concurrent edits. A full rebuild of all translation units and
  generated headers (Build03) resolved the crash; subsequent runs passed. Those
  failed attempts remain on disk and are not counted as successful validation.

- Build05 changes only the audit's expected-Life calculation to match production
  float multiplication order. At 830,990 Life, reassociation produced a 0.0625
  difference; the strict 0.01 check was retained. Six failed health-arm boss
  measurements were rerun successfully, along with their matching health-arm
  crowd cases. `Build04To05Changes.json` confirms no gameplay source changed.

### Paired damage findings

The final selection contains **240 successful measurements**: 96 neutral
before/after pairs (192 measurements), and 12 reported-loadout cases with all
four arms (48 measurements). No selected pair is missing or invalid. The
268 recorded attempts retain ten historical failed measurements and overlapping
repairs; the summary does not relabel failed attempts as passes. The earlier
five-second reported-loadout smoke test is also retained separately and is not
part of these comparison totals.

Evidence: `Saved/Validation/PassageBalance-20261002/Comparison.json` and
`Review.html`. Recreate them with
`python Scripts/summarize_passage_balance.py`. Raw cases and ledgers remain in
`Saved/Validation/EvolutionMaxDamage/Passage01-*`, `Passage02-*` and `Passage03-*`.

Against 250 durable targets with old enemy Life held constant, maximum-investment
Bird Swarm lost approximately **52%** of total damage per second and Stone Ward
approximately **56%**, consistently across both specializations and both
Evolutions. The second seed confirmed the Potency sparse/crowd comparison.
These are aggregated crowd ceilings, not per-enemy damage or normal-run DPS.

| Potency, seed 933271, durable 250 | Before total DPS | After total DPS | Reduction |
|---|---:|---:|---:|
| Bird Swarm | 860,125 | 413,478 | 51.9% |
| Stymphalian Flight | 2,088,018 | 1,012,837 | 51.5% |
| Murder of the Storm | 1,327,103 | 643,936 | 51.5% |
| Stone Ward | 4,798,133 | 2,104,138 | 56.1% |
| Titan's Boulder | 6,025,178 | 2,642,251 | 56.1% |
| Mountain's Embrace | 9,674,838 | 4,239,379 | 56.2% |

Finite 3/8/16-improvement builds retain working coverage and reduced underlying
damage. Actual damage reductions against mortal packs can be much smaller:
one-hit kills and the fixed replacement interval limit available Life. Some
contact bands miss a lone target entirely; supporting attacks can kill an
approaching target before its aura arrives. Valid zero-contact measurements
remain explicit, and a zero baseline never receives a percentage reduction.

The reported Keiana loadout's moving Aeacus fixture demonstrates separate effects:

| Chosen focal Evolution | Old powers + old Life | Old powers + new Life | New powers + old Life | Both changes |
|---|---:|---:|---:|---:|
| Stymphalian Flight | 2.89 s | 5.98 s | 4.25 s | 8.97 s |
| Murder of the Storm | 3.91 s | 8.17 s | 5.46 s | 11.27 s |
| Titan's Boulder | 3.42 s | 7.11 s | 5.14 s | 10.75 s |

Values are mean completed **spawn-to-death lifetimes**, excluding targets born
before the measured window and unfinished lives. The combined arm has only one
complete post-warmup boss life per listed case, so this is directional evidence,
not a statistically established boss kill-time estimate. Mountain's Embrace
recorded one defeat in the combined twenty-second measured window but no complete
post-warmup life, so no mean is invented. Boss attacks and phase gates are
suppressed; production encounter difficulty still needs human playtesting.

All 58 Evolution branches retain the existing controlled behavior/damage
regression and individual review in `Passage-EvolutionCoverage.md`. This pass
targets the two families responsible for 93.26% of the submitted run's damage;
it does not claim every other branch has been newly retuned or every build is
now balanced. New live reports provide the missing branch/timing evidence for
the next refinement.
