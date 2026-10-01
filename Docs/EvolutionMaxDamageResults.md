# Evolution damage audit — October 1, 2026

The largest problems are uneven coverage and enormous differences in how
Evolutions multiply crowd damage. Several Evolutions overwhelm the test's
replacement enemies, while a few kill fewer enemies or cover less ground than
their fully upgraded base power. No balance values were changed by this audit.

Completed **720 unique measurements**: all 696 primary cases and 24 additional
seed checks. Every retained case completed its full measurement window, with
zero unresolved validation findings. Five initial per-case timeouts were
successfully replaced by longer matching retries; their partial evidence remains
available.

## What was measured

The primary matrix covers all 58 implemented Evolutions and their 29 unevolved
parents, with Potency and Breadth tested separately against four crowd fixtures:
100, 250 and 500 durable enemies, plus 250 mortal enemies that replenish every
half second. This requires 696 cases: 464 evolved cases and 232 matched bases.
Each case uses five seconds of warmup and 30 measured seconds at 60 Hz.

Every applicable capped upgrade uses its authored maximum and highest legal
rarity. Uncapped upgrades receive five total purchases; Lunar Volley therefore
fires six crescents. This is a test budget, not a new gameplay limit. The nine
Legendary-only parent powers with no implemented Evolution are outside this
Evolution catalog.

These are synthetic maximum-investment builds on the neutral Fallen Hoplite at
run level 20, with no gear or permanent talents. Real purchase, prerequisite,
cadence and Divine Spark transactions are used. Qualified synthetic prior-run
mastery evidence is processed through the quest progression system in a detached
profile; it is not mastery earned by playing these fixtures. The complete
purchase budgets are not claimed to be obtainable by level 20 in normal play.
Necessary supporting powers and weapon triggers remain active; their damage is
reported separately, while their statuses and triggers still assist the focal
power. The fixtures are not solo-power builds or full-run survival simulations.

Six selected outliers also received two additional seeds, giving three seeds
for each selected Evolution and its matched base. That adds 24 new measurements.

## Findings that deserve attention

| Evolution and fixture | Damage per second | Compared with matched base | Interpretation |
|---|---:|---:|---|
| Storm Sovereign, Potency, 500 durable | 106,704,648 | 117.82× | Extremely high repeated chain and area damage |
| Athena's Procession, Breadth, 500 durable | 94,907,872 | 1,914.09× | Shared base damage becomes many full-damage emissions |
| Pillars of Judgment, Breadth, 500 durable | 86,965,102 | 1,753.90× | Overlapping impacts, links, second impacts and Echoes |
| Ball Lightning, Breadth, 500 durable | 208,861 | 0.47× | Fewer contacts and less coverage than the base's repeated large pulses |
| Sanguine Spears, Breadth, 500 durable | 93,524 | 0.62× | Repeatedly concentrates lines on nearby surviving targets |
| Winter's Crown, Breadth, 500 durable | 666,604 | 0.69× | Local targeted impacts lose the base's broad pulse coverage |
| Selene's Descent, Potency, 250 mortal | 66,109 | 0.74× | More resolved damage is wasted as overkill; fewer victims are killed |

These rows use the original seed, 933271. The complete table includes both
specializations and every crowd size; this selection is not a universal ranking.

### Selene's Descent: improve useful coverage before adding damage

In the Potency mortal fixture the unevolved Moon Scythe kills 6,306 enemies,
Harvest Orbit kills 9,320, and Selene's Descent kills 4,680. Selene's Descent
therefore kills about 26% fewer than its base despite higher resolved damage.
Its crowd never completely empties; the observed minimum is 120 live enemies.
Approximately 89% of its resolved damage is overkill, compared with 76% for the
base. Its durable100 damage is still 2.49× the base, so a blanket damage increase
would miss the practical weakness.

The base keeps seeking and piercing during its outbound journey and return.
Selene's Descent instead commits to a brief rise/fall, begins hitting after the
first quarter of its descent,
lands and immediately returns. Its target reservations separate target identities,
but do not necessarily separate landing areas. Overlapping or stale landings are
plausible contributors, not proven measurements from this harness.

Recommended next work: inspect landing waste and retargeting, spread landing
areas when practical, and preserve useful hits during the descent/return. Keep
the distinctive attack pattern. Relevant code: [Moon Evolution motion](../Source/ProjectRogue/RogueMoonAscension.cpp)
and [projectile contact handling](../Source/ProjectRogue/RogueProjectile.cpp).

### Ball Lightning, Sanguine Spears and Winter's Crown: large-crowd coverage

Ball Lightning hits harder per contact but has 16,987 contacts versus the base's
57,396 in Breadth durable500. It reaches 310 victims versus 500. At maximum
investment the base Static Field releases approximately 16 large pulses per
cast while travelling; Ball Lightning retains three smaller cores, nine
satellites and one discharge. Its repeated emissions do not scale with the
base's cadence-enhanced pulse count. Consider stronger pulse/secondary-emission
scaling and wider target distribution, not only a larger damage multiplier.

Sanguine Spears reaches 89 victims versus its base's 470. Its eight lines favor
nearby bleeding survivors. Winter's Crown reaches 112 versus 500; its eight
lances and local impacts likewise concentrate on nearby survivors. Both beat
their bases in the smaller durable100 fixture and perform well in the mortal
fixture. These are specific weaknesses against extensive surviving crowds,
not evidence that either Evolution is universally weaker.

Relevant code: [base Static Field pulses](../Source/ProjectRogue/RoguePowerMotion.cpp)
and [Evolution emissions and target selection](../Source/ProjectRogue/RoguePowerAscensionRuntime.cpp).

Lower-priority single-seed follow-ups include Storm Cage (Breadth durable500,
0.861× base), Bronze Avenger (Breadth mortal250, 0.874×), Murder of the Storm
(mortal250, approximately 0.92× in both specializations), and Seismic Crucible
(Potency mortal250, 0.919×). Their complete measurements are in the primary table;
these have not received additional seeds or the same depth of source review.

### Sacred Ground and Thunderbolt: the very high values are real

Sacred Ground's base divides its damage budget among eligible enemies. Its
Evolutions apply full root damage to many independently hitting emissions.
Athena's Procession produces 12 charge/sweep pairs; Pillars of Judgment produces
12 impact/link/second-impact sequences. At maximum Breadth and area investment,
overlap creates thousands of contacts per cast, with additional Consecration
Echoes. The evolved and base cast intervals are identical, approximately 1.008s.
The difference is the damage budget and contact count, not an audit-only faster
cast clock. Review these intended budgets before considering general spell buffs.

Thunderbolt's Storm Sovereign and Thunderhead similarly multiply waves, target
counts and area hits, with Storm Memory Echoes on qualifying emissions. Storm
Sovereign emits five waves with up to 64 targets per wave at this investment,
plus nine overload areas; its measured cast interval is approximately 0.219s.
Source review found no duplicate bookkeeping or recursive Echo contributing to
these headline values. The enormous output follows the authored attack behavior.

Relevant code: [base Sacred Ground budget](../Source/ProjectRogue/RogueDivinity.cpp)
and [Evolution emissions and Echo replay](../Source/ProjectRogue/RoguePowerAscensionRuntime.cpp).

### Soul Harvest: a population and processing concern

Ferryman's Passage reaches 2,107 simultaneous summons and 2,559 total actors in
the Breadth mortal fixture. Actual kill callbacks feed the population; these
are not direct synthetic soul grants. The audit supplies one documented
auxiliary kill per second to exercise the initial kill-driven mechanic, with
its damage excluded. Real crowd kills then feed the normal system.

Investigate summon lifetime, accumulation and the cost of maintaining that
population. This headless result identifies a stress risk; it does not establish
an in-game frame rate or justify silently capping attacks. Outside Soul Harvest,
the highest observed summon population is nine, including supporting summons.

## Three-seed confirmation

| Comparison | Ratio range across seeds 933271–933273 |
|---|---:|
| Selene's Descent / base, Potency mortal250 | 0.74206–0.74208× |
| Ball Lightning / base, Breadth durable500 | 0.46718–0.46928× |
| Storm Sovereign / base, Potency durable100 | 115.63–117.79× |
| Pillars of Judgment / base, Breadth durable100 | 1,397.81–1,406.17× |
| Sanguine Spears / base, Breadth durable500 | 0.62298–0.63335× |
| Winter's Crown / base, Breadth durable500 | 0.69250–0.70225× |

All six directions persist. Other reported cases use the primary seed only.
The [seed confirmation table](../Saved/Validation/EvolutionMaxDamage/SeedChecks/Review.html)
contains 36 measurements: 12 original cases and 24 additional cases.

## Interpretation limits

The mortal fixture uses actual minute-18 Ashen Dunes Dune Hoplite health:
423.848999 Life. Full replacement supplies about 211,924.5 Life per second and
500 enemies per second, shared with supporting damage. Multiple Evolutions
reach approximately 15,000 kills in 30 seconds. Similar results at this ceiling
mean they consume available enemies; they do not establish equal maximum damage.

Durable targets have one million Life, restored between simulation frames
without clearing statuses. They expose coverage and sustained damage but omit
ordinary death loops, low-Life executions and terrain. Enemies are stationary,
unshielded and retain their authored resistances. Larger fixtures also cover a
larger physical area. This is not a boss, shield-wall or moving-horde benchmark.

An empty-crowd flag records that no main targets remained at least once. It does
not measure starvation duration; a nonempty crowd can still leave individual
attacks without valid local targets. Very small differences, particularly below
1%, should not drive balancing without considering rounding and seed variation.
Weapon-triggered powers also depend on the weapon's timing and surviving targets;
very low focal damage in the mortal fixture is not an isolated measurement of
their per-hit strength.

Simulation processing time includes the harness and contention with concurrent
tests. It is not renderer performance. Timed-out partial cases are retained as
evidence, receive no comparison ratio, and are replaced only by completed
matching retries in the final result set.

## Evidence and validation

The audited gameplay source is commit
`9e3fd48abb8408e6cc90d65a2c8eb9bb1adfdf93` (0.24.0 Unleashed), plus the
development-only audit harness and damage observer. The editor harness was
compiled successfully; no playable release was rebuilt or launched.

Validation confirmed the exact 29-parent/58-Evolution matrix, identical purchase
routes within each pair, capped ranks and five purchases on uncapped tracks,
matching timing/target profiles/source hashes, conserved damage attribution,
and real death counts. No durable target died. All 453 source-file hashes and
the compiled editor DLL match the recorded harness. The largest absolute Life
rounding discrepancy was 0.460%, far below the major differences discussed here.
The reporting script passed syntax and comparison-guard checks; repository
whitespace checks passed.

- [Full primary comparison table](../Saved/Validation/EvolutionMaxDamage/Final/Review.html)
- [Primary CSV](../Saved/Validation/EvolutionMaxDamage/Final/AllCases.csv)
- [Full measurements and purchase manifests](../Saved/Validation/EvolutionMaxDamage/Final/AllCases.json)
- [Validation summary and superseded partial cases](../Saved/Validation/EvolutionMaxDamage/Final/Summary.json)
- [Source and compiled-harness verification](../Saved/Validation/EvolutionMaxDamage/SourceVerification.json)
- [Three-seed confirmation data](../Saved/Validation/EvolutionMaxDamage/SeedChecks/AllCases.csv)
- [Method and reproduction instructions](EvolutionMaxDamageAudit.md)

Player saves, stable identities, acquisition rules and gameplay values were
preserved. Recommendations above are proposed follow-up work, not changes made
by this audit.
