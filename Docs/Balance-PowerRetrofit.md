# Power retrofit: numerical and runtime validation

September 30, 2026. Native01, editor build04. The three ordinary-upgrade tests
and `ProjectRogue.Divinity.RetrofitBalanceSnapshots` passed. The measurements
cover all 38 independent powers and all four characters. This is a controlled
combat sample, not a full expedition or a player win-rate estimate. No damage
retuning was made from these results.

## Evidence and coverage

The engine log is `Saved/Validation/PowerRetrofit/Native01/Native.log`. The four
tests completed successfully between 07:45:16 and 07:45:21 UTC:

- `ProjectRogue.Divinity.OrdinaryUpgradeCatalogAndSignedProfiles`
- `ProjectRogue.Divinity.OrdinaryUpgradeChoiceControlsAndExhaustion`
- `ProjectRogue.Divinity.OrdinaryUpgradeOwnershipRuntimeAndNumericalLedger`
- `ProjectRogue.Divinity.RetrofitBalanceSnapshots`

These are four passing tests within a 63-test run that also reported failures
in older fixtures; this report does not claim the entire Native01 suite passed.

Artifacts are under
`Saved/Validation/PowerRetrofit/Native01/User/Saved/Diagnostics/`:

| File | Data rows | Purpose |
| --- | ---: | --- |
| `PowerNumericalLedger.csv` | 1,660 | 480 base-component values and 1,180 ordinary-upgrade stat values from the shared runtime helpers |
| `RetrofitBalanceSnapshots.csv` | 116 | Actual health damage, control samples, end counts, effects and CPU measurements |
| `RetrofitBalanceSources.csv` | 732 | Actual attributed damage and hits; all 38 independent power/summon sources observed |
| `RetrofitLegacyAnchorReference.csv` | 16 | Explicitly theoretical old/new Common rank-one component anchors |
| `RetrofitBalanceAnalysis.json` | Derived aggregates | Group means, outliers and coverage computed from the CSVs |

The ledger covers every parent rank through its configured maximum and all five
rarity multipliers: Common 1, Magic 1.2, Rare 1.45, Unique 1.75 and Legendary 2.1.
Non-Legendary ledger entries for Legendary-only powers are numerical coverage,
not legal acquisition fixtures. Runtime probes use their legal rarity.

The ordinary tests cover 76 appended cards, parent ownership, 4–6 upgrade
families per power, signed increments, the two-rank Agony cap, upgrade rarity
applied once, and fixed existing behavior cards. They exercise real Bird Swarm
cadence, Stone Ward contact/orbit properties and summon request modifiers.
Choice checks include lock, reroll, banish, parent-first selection, the six-power
limit, stale-parent rejection and near/full exhaustion.

## Controlled comparison

One reusable transient world runs fresh character profiles with no purchased
gear or talents. Every ordinary parent is rank two Rare; a Legendary-only parent
remains rank one Legendary. Each character receives the same configuration.
Each group is measured with zero new ordinary cards and again with both new
cards at rank one Rare per parent. These are equal-investment character
comparisons at each configuration, not a claim that the upgraded and base
configurations cost the same number of choices.

The first 112 cases are four characters × seven groups × one or twelve targets
× two upgrade configurations. Each lasts two seconds in 0.05-second steps.
Targets have 100,000 health and are repositioned to the same layout each step.
The hero moves forward for 0.5 seconds. Actual hero, divinity, summon,
projectile, enemy/status and VFX ticks run; the encounter director does not.

Critical chance is zero, with explicit diagnostic callbacks once per second:
primary volley at 60 damage, critical primary hit at 60 damage, damage taken at
1 damage, and a bleeding/summon-related death event. Soul Harvest additionally
receives 18 harmless setup death callbacks to bank three souls. These supplied
events make reactive sources observable; they are not naturally measured proc
rates, kill rates or sustainable DPS. Basic weapon damage is included in the
scenario totals and separately identified in the source CSV.

| Group | Powers |
| --- | --- |
| 0 | Thunderbolt, Static Field, Ion Sparks, Olympian Tempest, Blood Nova, Wrath of Ares |
| 1 | Frost Nova, Eternal Winter, Tidal Wave, Undertow, Riptide, Deluge |
| 2 | Retaliation, Sacred Ground, Divine Reprisal, Unbroken Oath, Wild Hunt, Stolen Time |
| 3 | Asphodel Legion, Shades of Styx, Ossuary Archers, Grave Captain, Soul Harvest, Funeral Rites |
| 4 | Army of the Forgotten, Procession of Styx, Alpha Pack, Thornlash, Bird Swarm, Stone Ward |
| 5 | Ember Fan, Cinder Trail, Fault Line, Granite Ring, Moon Scythe, Pestilent Bloom |
| 6 | Frozen Spikes, Searing Brand |

Group 6 contains two powers; other groups contain six. Groups also mix legal
Legendary-only and Rare parents. Cross-group totals therefore are not rankings
of equally priced six-power builds.

Mean actual health damage per second across the four characters, rounded to
one decimal. Gains are the mean of each character's paired percentage change.

| Group | Single: base → ordinary | Mean gain | Twelve targets: base → ordinary | Mean gain |
| --- | ---: | ---: | ---: | ---: |
| 0 | 817.1 → 859.5 | 5.2% | 4,820.8 → 5,376.9 | 11.5% |
| 1 | 1,222.6 → 1,531.9 | 25.3% | 11,495.4 → 15,357.3 | 33.6% |
| 2 | 5,794.9 → 6,433.0 | 11.0% | 11,207.6 → 12,665.4 | 13.0% |
| 3 | 334.1 → 489.8 | 46.6% | 983.1 → 1,442.3 | 46.8% |
| 4 | 598.4 → 833.2 | 39.2% | 1,853.9 → 2,457.5 | 32.6% |
| 5 | 389.9 → 443.1 | 13.7% | 3,766.3 → 4,276.4 | 13.6% |
| 6 | 372.9 → 478.7 | 28.4% | 1,681.1 → 1,856.5 | 10.4% |

Every paired group total increased. The smallest gain was 5.16% for the Fallen
Hoplite's single-target group 0; the largest was 48.26% for Hecate's twelve-target
group 3. These totals can conceal a declining individual source.

## Visible outliers and interpretation

Sacred Ground averaged 5,190.4 upgraded source DPS against one target and
5,190.4 total against twelve. This demonstrates its shared damage budget and
also exposes very high single-target burst. Its approved 3,000 Common raw
budget is not comparable to the former 18-per-enemy component without considering
target sharing and pulse delivery. It remains an explicit balance outlier.

Eternal Winter averaged 817.2 upgraded source DPS against one target and
9,806.4 total against twelve, the largest source in the dense sample. Stolen
Time followed at 3,129.9 dense-source DPS. Their area coverage and the supplied
triggers favor this arrangement; the sample does not establish full-run output.

The Agony tradeoff reduced Tidal Wave's individual mean source DPS from 118.0
to 102.2 against one target and 1,147.8 to 994.7 against twelve. Ember Fan fell
from 116.0 to 100.3 and from 1,147.8 to 996.0 respectively. Its signed flat damage
penalty applies to the first wave, while the cadence benefit does not produce
another completed wave in this two-second window. These are real measured
short-window losses, not hidden by the rising group totals.

Thunderbolt remained 330.3 source DPS in all four single/pack and base/upgraded
means: its additional range and cadence did not produce another completed cast
in the sample. Pestilent Bloom rose from 357.2 to 479.0 dense-source DPS, but its
four-second living phase extends beyond the measurement. Traveling waves,
projectiles, returning scythes and delayed effects may still be active at cutoff.
No fixture drains them after the clock stops, so this is burst-window damage,
not full-cast damage or steady-state DPS.

The largest difference between total attributed damage and actual target HP
loss was 0.00003. All 38 independent sources dealt observed damage. This supports
attribution and delivery coverage; it does not establish equal power strength.

## Fixed late-Dunes workload

Four additional cases use 96 real Dunes enemy archetypes, including armored
vanguards and veteran spellcasters, at a configured 18-minute run clock. Each
lasts four seconds and uses Thunderbolt, Static Field, Eternal Winter, Pestilent
Bloom, Sacred Ground and Asphodel Legion with the same ordinary upgrades.
Enemy AI, real projectiles, statuses and summons tick. The prior 18 minutes and
encounter spawns are not simulated. Hero health is diagnostic (1,000,000), so
survival and defensive balance are not measured.

| Character | Actual HP damage | DPS | Controlled samples | Enemies remaining | Allies, final / peak | VFX peak | CPU step mean / p95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Fallen Hoplite | 22,406.6 | 5,601.6 | 28.93% | 49 | 1 / 3 | 51 | 2.849 / 5.426 ms |
| Hecate | 27,636.4 | 6,909.1 | 34.82% | 37 | 2 / 3 | 53 | 2.109 / 4.893 ms |
| Atalanta | 22,270.8 | 5,567.7 | 30.28% | 50 | 2 / 3 | 53 | 2.815 / 4.947 ms |
| Keiana | 21,307.9 | 5,327.0 | 30.42% | 51 | 2 / 3 | 56 | 2.289 / 4.615 ms |

Controlled samples mean the fraction of sampled living enemies with movement
slow greater than zero, not prevented attacks. Projectile counts in the CSV
include `ARogueProjectile` only; Dunes bolts and warning actors tick but are not
included in that counter. Last-sampled/peak counted projectiles were 0/1, 1/1,
1/1 and 0/0 for these four cases respectively.

Across all 116 cases, the largest VFX count was 74 of 160, with zero capacity
drops. Peak allies were 15; peak counted projectiles were eight, with at most
four at the last sample. The largest scenario CPU p95 was 6.452 ms. These CPU
measurements include manual simulation and diagnostic actor scans. They are
CPU-only measurements, not rendered frame times, GPU timings or a clean
standalone hardware benchmark. They cannot establish late-game frame rate.

## Historical anchor reference

The CSV below is calculated from old formulas and new approved raw anchors.
It is explicitly theoretical: no old executable was run for this comparison.
Rarity, rank growth, multipliers, hit counts, cadence, target sharing and control
are outside these values. See `PowerNumericalBaselines.md` for component units
and source qualifications.

| Component | Old Common rank-one raw | New Common rank-one raw | Anchor ratio |
| --- | ---: | ---: | ---: |
| Thunderbolt | 50 | 300 | 6.000 |
| Static Field | 26 | 20 | 0.769 |
| Olympian Tempest | 110 | 300 | 2.727 |
| Eternal Winter | 95 | 500 | 5.263 |
| Tidal Wave | 36 | 100 | 2.778 |
| Riptide | 22 | 100 | 4.545 |
| Deluge | 105 | 150 | 1.429 |
| Sacred Ground | 18 per enemy | 3,000 shared budget | 166.667, different units |
| Divine Reprisal | 20 | 100 | 5.000 |
| Wild Hunt | 11.7 at basic damage 18 | 50 | 4.274, changed pipeline |
| Stolen Time, timed release | 55 | 100 | 1.818 |
| Stone Ward | 22 | 25 | 1.136 |
| Ember Fan | 32 | 100 | 3.125 |
| Moon Scythe | 39 | 100 | 2.564 |
| Frozen Spikes | 40 | 100 | 2.500 |
| Searing Brand, before stored heat | 26 | 200 | 7.692 |

## Fixture corrections and rerun

Native01's older Stone Ward assertions still expected the former 22 damage.
Those expectations now use the approved 25 while retaining contact, sweep,
frame-step, moving-target and world-rebase checks. Alpha Pack's replacement
assertion had waited two seconds after its existing four-second replacement
delay began; it now verifies no early replacement, then advances past four
seconds before checking restoration and mixed formations.

Undertow's older expectations omitted its already-existing 0.85 multiplier and
used a superseded 35% Pressure bonus. Expectations now use 0.85 and the existing
25% Pressure bonus. Geometry, slow, terrain, immunity and the 15% vulnerability
checks remain. These are fixture updates, with no production changes.
Editor build05 and the Native02 rerun passed all corrected Pan and Undertow
tests. The numerical/balance CSVs still identify their original Native01 run;
no damage retuning occurred between the two runs.
