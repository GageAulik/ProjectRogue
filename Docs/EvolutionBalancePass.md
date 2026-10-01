# Evolution balance pass — October 1, 2026

Status: the frozen implementation compiles, all 32 targeted native regressions
pass, and all 411 after-cases complete successfully: 390 matched before/after
cases plus 21 supplemental role, seed and lifetime cases. The main comparison
measures all 29 supported parents and all 58 implemented Evolutions, with zero
unmatched or noncomparable rows. One precision warning remains disclosed below.
This is an unreleased source change; no playable build was packaged or published.

Browse the [complete comparison](../Saved/Validation/EvolutionBalance/Final/Review.html),
its [written report](../Saved/Validation/EvolutionBalance/Final/Report.md), and the
[supplemental review](../Saved/Validation/EvolutionBalance/SupplementalReview/Review.html).
The [58-Evolution role review](../Saved/Validation/EvolutionBalance/Final/RoleReview.html)
records each branch's coverage, measured ratios and retained exceptions.

This pass follows the [maximum-investment audit](EvolutionMaxDamageResults.md)
and the player's report that Thornlash deals excessive damage. The review scope
is all 29 supported parent powers and their 58 implemented Evolutions. The nine
Legendary-only parents whose Evolutions are deferred remain outside that catalog.

## Balance intent

Evolutions keep their distinct attack patterns and should provide a useful
advantage in their intended role. Approximately two to five times the matched
base's useful damage is an initial review guideline, not one runtime damage
clamp or a requirement that every power deal the same damage. A narrow
single-target base gaining piercing or area coverage can justifiably exceed
that crowd ratio while remaining reasonable against a boss. Control, range,
investment, overkill and coverage matter alongside raw damage.

Thornlash's sparse-target concentration and overlapping branches were the first
priority. Storm Sovereign, Thunderhead, Athena's Procession and Pillars of
Judgment also received explicit complete-cast budgets: their previous extreme
results followed actual independently damaging attacks, rather than duplicate
reporting or recursive Echoes. The correction preserves the visible
attacks while making their combined contribution deliberate.

Selene's Descent, Ball Lightning, Sanguine Spears and Winter's Crown received
coverage and targeting changes. A lower crowd result is not by itself a reason to
multiply damage; stale or overlapping targets can waste an already strong hit.
Other Evolutions receive bounded regression comparisons and source review.

## Target distribution and repeated-hit rules

Base Thornlash's damage numbers are unchanged. In the focused pre-change boss
comparison it had the lowest damage of the six compared parents, so that result
did not support another blanket base-power nerf. Its direct hits previously
bypassed directional guards. Base and evolved vines now supply their actual
root as the attack origin, so a raised shield can reduce a frontal Physical hit
while a hit from behind keeps its ordinary damage. This is a delivery correction,
not a reduction to the base damage coefficient.

Hydra Vines and Labyrinth of Thorns
reserve distinct available targets and share their hit records across paths
belonging to the same attack phase. Crossing vines cannot multiply one phase's
damage against the same victim. Hydra retains its opening strike and two bites;
Labyrinth retains its opening network and contraction. Branches reserve new
victims beyond the opening paths, and their visuals remain attached to their
actual origin and destination.

Blood Nova and Frost Nova Evolutions also distinguish overlapping art from
intended repeated strikes. Crimson Maelstrom can hit an enemy once per crown
and once on collapse. Sanguine Spears releases its eight spears in three waves,
with one hit per victim in each wave. Winter's Crown can hit a victim once with
its lances and once with its crystal eruptions. Glacial Rupture can hit once
with its front and once with its eruptions. These are per-phase hit records,
not limits on the total number of enemies the powers can affect.

Ball Lightning, Storm Cage, the Frost Nova Evolutions, Sanguine Spears and
Winter's Pursuit distribute their initial destinations across separated
enemy groups. Static Field's transformed repeating attacks also scale their
emission count with pulse cadence. A lone target still receives an authored
attack pattern; extra overlapping graphics no longer imply arbitrarily many
full-strength hits where phases share a hit record.

Within one Static Field storm, each additional pulse that reaches the same
enemy keeps 65% of the preceding pulse's damage against that enemy. Each pulse's
pieces share its multiplier; the reduction does not advance for every separate
piece. A new storm starts fresh. Ball Lightning's final discharge is excluded
from this repeated-pulse reduction. This preserves cadence-earned emissions
and new-target coverage without applying every extra pulse at full damage to
one surviving target.

Static Field's transformed casts advance on a fixed 60 Hz combat clock, carrying
unused time across updates. This keeps contact order, per-victim pulse strength
and captured Echo damage independent of frame partitioning. Passing regressions
compare a five-second update, 120 Hz updates and uneven updates with separated
targets, as well as pause, rebasing, new victims and cadence faster than that
combat clock. This is a simulation rule, not a claim about rendered frame rate.

Storm Loom's traveling surges damage their selected endpoints rather than
piercing all intervening enemies again. Its branching networks remain. Winter's
Pursuit sends fronts toward up to three distinct available targets; each front
has six advancing eruptions at 0.35 captured damage each and a terminal burst
at 1.20. It no longer duplicates all three fronts onto one scarce target. These
coefficients precede resistance, statuses and Echoes, and are not measured DPS.

## Lightning and Sacred Ground cast budgets

Storm Sovereign and Thunderhead keep their branching generations, repeated
waves and seeking discharges. Each wave reserves distinct victims; its lightning
arcs damage their intended endpoints. The cast's offensive damage allocation
scales with Stormchain investment and the number of available intended victims,
then is shared across the authored attacks. More visual pieces do not each
receive an entire cast's allocation.

For Stormchain rank `I` and `N` available targets at commitment, the allocation
uses `min(1 + 2I, N)` target units. Storm Sovereign gives its network
`(2.6 + 0.12I)` captured damage per target unit; Thunderhead uses
`(2.5 + 0.12I)`. Each adds `(0.5 + 0.08I)` per target unit for its independent
discharges. The networks divide that allocation across waves, and discharges
divide theirs across their intended contacts. Conduction and earned Echoes
retain their separate rules. These coefficients describe the authored direct
attack budget before defenses, statuses and Echoes, not a fixed measured DPS
multiplier.

Athena's Procession keeps twelve guardians in three waves, with charges and
sweeps. Pillars of Judgment keeps twelve seeking pillars, their links and second
impacts. Their direct cast allocations are respectively 3.5 and 4.0 times the
captured Sacred Ground damage, shared by intended contacts across those attacks.
The allocation is calculated once when the cast commits. Later deaths or
movement do not increase the damage assigned to remaining victims. Healing
retains its existing amount and separate recovery; extra guardians and pillars
do not multiply it.

The final Potency/late comparison used sixteen legal improvement purchases and
the single durable target and controlled moving-boss fixtures. In those sparse
cases, Storm Sovereign measured 2.78–3.50 times its matched base, Thunderhead
2.62–3.40, Athena's Procession 3.33–3.49, and Pillars of Judgment 3.00–3.99.
These are actual final focused measurements supporting the two-to-five-times
role guide; they do not establish the result for every possible build. See the
[final specialist comparison](../Saved/Validation/EvolutionMaxDamage/BalanceAfterSpecialistsLateComparison/Report.md).
Its much higher approaching-crowd ratios compare broad seeking attacks with
narrower base coverage and a limited supply of mortal targets; they do not
justify applying one universal runtime damage clamp.

## Soul Harvest and transformed summons

Soul Harvest now stores up to eight souls, enough for two groups. Four souls
raise a rank-sized group of temporary spirits, at most once every two seconds.
Kills and passive generation cannot accumulate an unlimited reserve. Soul
collection effects play only when the reserve actually increases.

This is a source-specific recruitment rule. It does not introduce a shared army
capacity, dismiss existing summons or weaken individual summons as the army
grows. Parent rank still adds members to each group. Source specialization and
owner duration bonuses still extend their lifetime. Every successful power
improvement retains its offensive cadence benefit for spirit attacks; that
attack interval is separate from the fixed recruitment recovery.

At rank three, sustained recruitment is limited to 1.5 spirits per second.
Previously, the audit's supply of 500 kills per second could fund 62.5 spirits
per second before passive generation. These are calculations from the
recruitment rules, not measurements of population or performance. Actual
population still depends on lifetime, deaths and placement.

For the existing neutral maximum-investment fixtures, Legendary Unfinished
Business at rank three supplies a 2.575 duration multiplier. Potency therefore
gives 22.66 seconds of life per harvested spirit, and Breadth gives 38.625
seconds. At sustained full recruitment with no spirit deaths, the calculated
Soul-only peak is at most 36 and 60 respectively. The original five-second
warmup plus thirty-second measurement lasts only 35 seconds, shorter than the
Breadth lifetime; it can show at most 54 harvested spirits before other summons
are counted. The longer stress comparison is recorded separately below. These
are calculated bounds for those fixture stats, not gameplay caps or substitutes
for measured population results.

Transformed summon attacks retain their strokes, charges, arrows, escorts,
heads and landings. Damage is distributed more conservatively among those
pieces. The following coefficients are fractions of one captured summon attack,
before target resistance, statuses and Echoes; they are not measured DPS ratios.

| Evolution | Previous authored pieces | Revised authored pieces |
|---|---|---|
| Phalanx of the Dead | Three strokes at 1.20 each | Three strokes at 0.85 each |
| Myrmidon Charge | Charge 1.70, two escorts 1.00 each, landing 1.60 | Charge 0.90, two escorts 0.45 each, landing 0.70 |
| Choir of Lament | Three shades at 1.35 each | Three shades at 0.60 each |
| Soul Weavers | Five links: three 0.55 pulses and a 0.80 burst per link | Five links: three 0.15 pulses and a 0.20 burst per link |
| Bone Ballistae | Three bolts: 1.60 travel and 0.80 impact each | Three bolts: 0.80 travel and 0.40 impact each |
| Rain of the Ossuary | Seven landings at 1.30 each | Seven landings at 0.50 each |
| Colossus of the Grave | Sweep 1.80, slam 1.50, wave 1.20 | Sweep 1.00, slam 0.80, wave 0.60 |
| Standard of the Fallen | Thrust 1.20 and five charges at 1.20 each | Thrust 0.75 and five charges at 0.45 each |
| Ferryman's Passage | Skiff 2.00 and two reapers at 0.95 each | Skiff 1.25 and two reapers at 0.50 each |
| Reaping Host | Three passes at 1.60 each | Three passes at 0.55 each |
| Hounds of Hades | Rush 1.50, three bites at 1.00 each, landing 1.20 | Rush 0.45, three bites at 0.40 each, landing 0.40 |

Moon Hunt keeps its existing every-third-attack transformation. A target need
not intersect every piece in these patterns; adding a row's numbers describes
a possible overlap budget, not a guaranteed hit or a per-enemy limit.

## Comparison method

The comparisons use the source-attributed native audit and saved pre-change evidence.
The extended harness adds a lone durable target, eight mortal enemies, a moving
elite, a moving boss and an approaching group of 64 mortal enemies. These
supplement the existing 100/250/500 durable crowds and 250 mortal-enemy fixture.
The before/after report must identify exactly which comparisons were executed;
tooling support is not evidence that every combination was tested.

The bounded build tiers spend 3, 8 and 16 ordinary improvement purchases at
Common, Rare and Unique rarity ceilings respectively, using run levels 8, 12
and 20. Power Scroll acquisitions and prerequisite powers are recorded
separately. The maximum-investment tier retains authored rank limits and five
total purchases on uncapped upgrades. Potency and Breadth remain separate.
Real acquisition and Divine Spark transactions record their prerequisites and
upgrade histories in detached profiles with explicit synthetic mastery evidence.
Gear and permanent talents remain neutral.

These are legal purchase-budget comparisons, not predictions of random offers
or proof that a particular build is guaranteed during a normal run. Moving
enemies follow controlled paths with actual slows. The Talos fixture uses its
final-encounter profile and an explicit final-phase setup so it can die; its
attack patterns are suppressed. It is not a complete boss fight or survival
simulation. The approaching formation translates toward the player and also
responds to slows. Enemy attacks remain suppressed across these fixtures.

Each retained result records actual Life removed, resolved damage, overkill,
deaths, source attribution, coverage and processing cost. Per-victim records
retain contacts and lifetime until death. Supporting damage and auxiliary prey
are separated from the focal power. The peak summon count includes supporting
armies and the auxiliary kill-driver summons, whose lifetime also inherits the
owner's duration bonuses; it is not a count of harvested spirits alone.
Delivery tags overlap and must not be
summed. Mortal replenishment can limit throughput; durable targets omit normal
death loops and must not die. Warmup and measured windows are explicit in each
case. Multiple seeds confirm significant selected findings rather than repeating
every expensive fixture indiscriminately.

The separate Soul Harvest regression exercises the kill-callback boundary,
reserve saturation, recruitment recovery, pause and reset, real upgrade
transactions, lifetime refresh and expiry, sustained recruitment, and coexistence
with another source's summons. Real deaths and their feedback remain covered by
the combat audit; direct callback stress is not presented as a full combat run.

## Final focused results and checks

The [final development compile](../Saved/Logs/EvolutionBalance-ChangedBuild03.log)
succeeded. The [native regression report](../Saved/Validation/PowerRetrofit/EvolutionBalanceFinal01/Report/index.json)
records 32 successes, zero failures, zero warnings and zero unrun tests. It covers
committed transformations, Thorn phase and guard rules, Static Field delivery,
seeking Moon Scythes, companion inheritance, Soul recruitment and lifetime,
offensive cadence, Echoes, uncapped armies, Divine Spark transactions and world
lifecycle, all six Power Scroll rewards, and separate weapon progression.

All 144 focused after-cases passed. They cover ten parent powers and twenty
Evolutions: 48 base cases and 96 evolved cases. Each uses seed 933271, a
five-second warmup and a thirty-second measured window. Counts include base
cases; they do not imply all 58 Evolutions received every focused fixture.

| Batch | Investment and specialization | Fixtures | Completed cases |
|---|---|---|---:|
| [Thorn early](../Saved/Validation/EvolutionMaxDamage/BalanceAfterSmoke/Results.jsonl) | Three purchases, Potency | Single target, moving boss | 6 |
| [Thorn mid](../Saved/Validation/EvolutionMaxDamage/BalanceAfterThornMidComparison/Report.md) | Eight purchases, Potency and Breadth | Single target, eight mortal enemies, moving elite, moving boss, approaching 64 | 30 |
| [Thorn maximum](../Saved/Validation/EvolutionMaxDamage/BalanceAfterThornMaxComparison/Report.md) | Maximum investment, Potency and Breadth | Same five fixtures | 30 |
| [Specialists late](../Saved/Validation/EvolutionMaxDamage/BalanceAfterSpecialistsLateComparison/Report.md) | Sixteen purchases, Potency | Single target, moving boss, approaching 64 | 54 |
| [Summons mid](../Saved/Validation/EvolutionMaxDamage/BalanceAfterSummonsMidComparison/Report.md) | Eight purchases, Potency | Single target, moving boss | 24 |

The four larger comparison reports contain 138 matched before/after pairs and
zero unmatched or noncomparable rows. Their seed, budget, purchase receipts,
target profile, supporting sources and timing match. Base-to-Evolution ratios
use the same source version; before-to-after comparisons intentionally span
the implementation change.

Representative maximum-investment Thorn results are actual Life removed per
second, rounded here to whole numbers:

| Evolution / Potency fixture | Before DPS | After DPS | Reduction | After / matched base |
|---|---:|---:|---:|---:|
| Hydra Vines / single target | 11,004 | 1,424 | 87.1% | 2.33× |
| Hydra Vines / moving boss | 47,985 | 5,160 | 89.2% | 2.81× |
| Labyrinth of Thorns / single target | 7,382 | 1,525 | 79.3% | 2.49× |
| Labyrinth of Thorns / moving boss | 32,713 | 5,859 | 82.1% | 3.19× |

At mid investment, both Thorn Evolutions measure 2.16–2.37 times base against
the single target and 2.48–2.69 times base against the moving boss across both
specializations. Maximum-investment approaching-crowd ratios remain 4.76–10.31
times base. Their wider coverage remains valuable; removing per-phase overlap
does not require making their crowd coverage equal to base Thornlash. Directional
guard correction also affects base and evolved comparisons where the fixture
faces the vine root; unchanged base coefficients do not imply identical measured
base damage after that fix.

The final late-investment Static Field results resolve the earlier pilot's
over-concentration: Storm Cage measures 3.37 times base against the single
target and 3.40 against the moving boss; Ball Lightning measures 4.14 and 4.89.
Their approaching-crowd damage is respectively 5.0% and 18.4% above the original
baseline, preserving the targeting improvement while reducing repeated hits on
one victim. Blood Nova and Frost Nova's four Evolutions measure 2.39–3.78 times
base across those sparse fixtures, while approaching-crowd coverage remains
3.24–13.04 times base.

The summon-focused final sample retains a spread of roles rather than forcing
every branch to exactly the same ratio:

| Evolution | Single-target / base | Moving-boss / base |
|---|---:|---:|
| Hounds of Hades | 3.94× | 2.05× |
| Moon Hunt | 4.52× | 1.94× |
| Bone Ballistae | 1.87× | 2.09× |
| Rain of the Ossuary | 5.56× | 2.92× |
| Choir of Lament | 1.49× | 1.50× |
| Soul Weavers | 3.00× | 3.04× |
| Ferryman's Passage | 2.12× | 2.24× |
| Reaping Host | 1.75× | 1.87× |

These are the mid Potency samples, not all builds. Choir and Reaping's smaller
single-target benefits and Rain of the Ossuary's higher stationary result remain
visible review points; the role guide is not a guarantee that every measured
case falls inside two to five times base.

One focused case reports a precision warning: `Thornlash.Base.Breadth.single.mid`
records 1,957.50 actual Life removed versus 1,978.65 resolved damage, a 1.07%
gap from repeated small hits against the durable target's floating-point health.
The case completed successfully. Keep both values and the warning; do not read
changes of that size as meaningful balance differences or relabel resolved
damage as actual Life removed. The comparison command returns nonzero because
that warning exceeds its one-percent threshold; it does not indicate an audit
case or native-test failure. No other validation issue is reported.

## Final crowd, mortality and stress results

The [complete main comparison](../Saved/Validation/EvolutionBalance/Final/Review.html)
contains 390 valid before/after pairs, all completed successfully. Its
[written report](../Saved/Validation/EvolutionBalance/Final/Report.md) identifies
the exact measured cases and role coverage; there are zero unmatched or
noncomparable rows. The 144 focused cases above are included in this total.

| Main comparison component | Cases |
|---|---:|
| Focused early, mid, late and maximum investment | 144 |
| All 29 parents and 58 Evolutions, maximum Potency and Breadth, 250 durable enemies | 174 |
| Selected maximum-investment 500-enemy durable cases | 24 |
| Selected maximum-investment 250-enemy mortal cases | 48 |
| Total matched before/after cases | 390 |

Every measured Evolution case exceeds its own matched base's actual Life DPS.
That is specific to the executed fixtures, not a guarantee about every run.
For example, maximum Potency Hydra Vines is only 1.035 times base against 250
durable enemies, and Labyrinth is 1.727 times base there; their moving-boss
ratios are 2.81 and 3.19. At maximum Breadth in that crowd, their ratios are
2.11 and 2.24. The correction removes concentrated overlap while allowing
different coverage and movement patterns to produce different outcomes.

Selected maximum Breadth results against 500 durable enemies show both the
excessive budgets and the previously weak coverage cases corrected:

| Evolution | Before / matched base | After / matched base |
|---|---:|---:|
| Athena's Procession | 1,914.09× | 3.56× |
| Pillars of Judgment | 1,753.90× | 4.07× |
| Storm Cage | 0.86× | 1.49× |
| Ball Lightning | 0.47× | 2.10× |
| Sanguine Spears | 0.62× | 1.44× |
| Winter's Crown | 0.69× | 1.25× |

Selene's Descent also improves against mortal crowds: its maximum Potency
Evolution/base ratio rises from 0.742 to 2.040, and Breadth rises from 0.660 to
1.138. In the matched thirty-second mortal Soul Harvest Evolution cases, peak
total summons fall from 1,474–2,107 to 43–58. These are total counts including
supporting summons, not a global capacity or a harvested-spirit count.

Mortal throughput can run into the supply of replacement targets. Maximum
Potency Thunderbolt's evolved mortal throughput is unchanged despite large
durable-target damage reductions. That is a limitation of that throughput
fixture, not evidence that the direct damage changes did nothing.

The [final integrity check](../Saved/Validation/EvolutionBalance/FinalIntegrity.json)
verifies all 454 recorded source files against the frozen manifest and confirms
that the development DLL hash matches Build03. The main after-records share one
source fingerprint. The integrity record also confirms 32 native successes,
zero failures or unrun checks, and no playable package creation.

No frame-rate improvement is claimed. The selected 500-enemy Thunderbolt audit
took about 283 seconds versus 239 seconds previously, with uncontrolled
concurrency and environment conditions. That elapsed time is not a calibrated
performance comparison or rendered frame time. High-cadence storms and dense
branching remain a processing-cost risk to check during human playtesting.

The selected [Soul Harvest turnover stress](../Saved/Validation/EvolutionMaxDamage/BalanceFinalSoulTurnover/Results.jsonl)
completed three maximum-investment Breadth cases with five seconds of warmup
and sixty measured seconds against replenishing mortal enemies. That window
exceeds the harvested spirits' 38.625-second lifetime. The
[supplemental review](../Saved/Validation/EvolutionBalance/SupplementalReview/Review.html)
validates all 21 role, seed and lifetime cases with no reported issues.

| Soul Harvest form | Actual Life DPS | Focal kills | Peak total summons |
|---|---:|---:|---:|
| Base | 176,890 | 25,099 | 67 |
| Ferryman's Passage | 210,501 | 29,812 | 67 |
| Reaping Host | 208,153 | 29,473 | 67 |

Ferryman and Reaping measure 1.190 and 1.177 times the matched base's useful
damage here. Replenishing mortal prey can limit throughput, so these ratios do
not replace their sparse-target comparisons or imply that attack coefficients
changed during the stress run.

The peak of 67 is consistent with at most sixty harvested spirits plus seven
supporting or auxiliary summons in this fixture: three Bound Shades and up to
four overlapping kill-driver summons. The kill-driver lifetime also inherits
the duration bonus. This verifies a bounded recorded peak across a window long
enough for lifetime turnover, not a frame-by-frame population plateau. The
older maximum-investment audit recorded a peak of 2,107 total summons in its
shorter mortal fixture; the sixty-second result is a supplemental stress check,
not a matched-window percentage reduction. Recruitment and genuine expiry,
rather than a shared army cap, bound the population.

Six additional maximum-investment Potency moving-boss cases confirmed Thornlash
across [seed 933272](../Saved/Validation/EvolutionMaxDamage/BalanceFinalThornSeed2/Results.jsonl)
and [seed 933273](../Saved/Validation/EvolutionMaxDamage/BalanceFinalThornSeed3/Results.jsonl).
Hydra Vines measured 2.784 and 2.854 times the corresponding base; Labyrinth of
Thorns measured 3.141 and 3.215. These agree with the original seed's 2.81 and
3.19 ratios and support the sparse-target correction beyond one random seed.

## Role exceptions retained after review

Twelve [maximum-investment Potency role checks](../Saved/Validation/EvolutionMaxDamage/BalanceFinalRoleExceptions/Results.jsonl)
cover Frozen Spikes and Searing Brand, their bases and both Evolutions, against
a single durable target and the moving boss. All complete successfully on the
frozen source; the [role comparison](../Saved/Validation/EvolutionBalance/RoleExceptionsReview/Review.html)
contains the complete records.

| Evolution | Single-target / base | Moving-boss / base |
|---|---:|---:|
| Glacial Colonnade | 4.20× | 4.52× |
| Winter's Pursuit | 2.25× | 2.91× |
| Typhon's Brand | 5.18× | 5.08× |
| Phoenix Seal | 6.03× | 5.49× |

Frozen Spikes begins as a short captured lane with one hit per enemy per
sequence. Colonnade's advancing pillars and shards, and Pursuit's separated
seeking fronts, change its coverage. High crowd ratios alone would conceal
that the focused sparse-target measurements sit inside the review guide.
Pursuit retains the new per-front allocation and distinct-destination rule;
Colonnade did not need another coefficient change in this pass.

Against 500 durable enemies, maximum Potency Winter's Pursuit falls from 25.71
to 8.65 times base, while its sparse-target checks remain 2.25–2.91. Storm Loom
falls from 219.73 to 72.27 times its narrow base in the same crowd size. It
retains branching coverage as a crowd-chain role exception; the endpoint-only
surge correction removes one amplification path rather than making its network
equivalent to a basic spark. This and other high crowd ratios remain visible in
the complete role review and warrant human encounter testing. Completion of
the audit is not a claim that every ability is equally strong in every role.

Searing Brand's Evolutions remain above the initial two-to-five-times
guide in these sparse cases. They consume an eligible critical basic attack
after recovery and preserve captured banked heat; the extra streams, landing
and eruptions are deliberate parts of their transformed attack. Their seeking
coverage contrasts with the base's strike on one critical-hit victim, while
their hits cannot recursively produce more Brands. These branches are retained
as explicit high-investment burst exceptions, not described as fully equalized.
They remain priorities for human encounter testing. A universal runtime clamp
would erase that role without resolving targeting, cadence or wasted damage.

## Preserved rules and delivery limits

Stable saved identities, weapon progression, six independent power slots, Power
Scroll rewards and Divine Spark spending are unchanged. Evolution still requires
three successful improvements to the owned power; initial acquisition does not
count. Offensive cadence remains separate from healing and movement. Stone Ward
retains its approved ability to hit every eligible enemy on new contact.

This work compiled and ran isolated development validation. It did not package
or upload a release, launch a playable build, or modify player saves.
Headless processing cost includes the fixture and concurrent test workload; it
does not establish rendered frame rate. Human playtesting remains necessary to
judge readability, encounter pressure, progression and the feel of these changes.
