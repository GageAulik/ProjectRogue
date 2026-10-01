# Power numerical baselines and rarity scaling

Current 0.24.0 rules: [Unleashed cadence and scaling](UnleashedCadenceAndScaling.md),
[all 58 Evolution branches](EvolutionUnleashedLedger.md), and the
[upgrade compatibility matrix](PowerUpgradeCompatibility.md) supersede earlier
offensive timing and Evolution damage-budget expectations. Independent source
damage now includes a 1.5 multiplier, and the existing numerical tracks have
the revised coefficients recorded there. Historical measurements and research
values below remain labeled for their original version.

Decision recorded September 30, 2026. This is the original numerical
specification used by the power retrofit; it is retained as source research.
Current runtime multipliers and validation are linked above.

The user approved using Halls of Torment damage numbers as the base and Styx's
existing rarity scaling. This supersedes the earlier provisional 10–15% damage
suggestions. Use verified ordinary damage-trait increments as the Common
upgrade values. For a directly mapped attack component, use the verified raw
ability damage as its Common rank-one anchor. Preserve Styx's damage types,
acquisition rules, roles and existing upgrade compatibility.

## Authoritative rarity factors

`URogueDivinity::QualityMultiplier` in
`Source/ProjectRogue/RogueDivinity.cpp` returns the following factors.
`GetValue` currently multiplies an entry's rank by its quality factor.

| Rarity | Factor |
| --- | ---: |
| Common | 1.00 |
| Magic | 1.20 |
| Rare | 1.45 |
| Unique | 1.75 |
| Legendary | 2.10 |

Call the shared helper; do not introduce a competing table in gameplay or UI.
For an ordinary additive numerical upgrade with source increment `b`, use
`b * upgradeRank * QualityMultiplier(upgradeRarity)`, where its profile supports
linear ranked growth. The rank is this upgrade's rank, not the number of total
power acquisitions or character levels. Preserve non-linear profiles and fixed
behavior exceptions explicitly rather than silently forcing them into this rule.

| Common increment, rank one | Common | Magic | Rare | Unique | Legendary |
| --- | ---: | ---: | ---: | ---: | ---: |
| +20% damage | +20% | +24% | +29% | +35% | +42% |
| +30% damage | +30% | +36% | +43.5% | +52.5% | +63% |
| +10 flat damage | +10 | +12 | +14.5 | +17.5 | +21 |
| +100 flat damage | +100 | +120 | +145 | +175 | +210 |

The table shows internal values. Shared formatting rounds damage and percentages
to whole numbers: +43.5% displays as +44%, while calculations retain precision.
For example, a +20% track at rank three Rare contributes +87%, not +29% and not
three compounded 29% multipliers. A +10 flat track at rank two Rare contributes
+29 flat damage. Its rarity belongs to the upgrade, not automatically its parent.

For a recalibrated attack component, normalize the existing Common rank curve
as `G(rank)`, with `G(1)=1`, then anchor it to the source's raw damage `D0`:
`component damage before purchased numerical upgrades = D0 * G(rank) * Q`.
Use the parent's rarity for this component. Record the chosen curve explicitly;
do not additionally multiply by rank or apply an old rarity term hidden inside
`G`. For a new component without an established rank curve, specify its rank
growth before implementation instead of inventing it from the source's average
DPS. Fixed behaviors and named specialization formulas retain their own rules.

Keep parent damage, flat upgrade additions, percentage damage bonuses, critical
calculation, statuses and the game's existing source/hero modifiers separate.
Apply each exactly once through the shared damage pipeline. Do not multiply an
upgrade's rarity into its parent again, or apply the same rarity to both a
captured hit and its Echo. At rank one, an otherwise unmodified 100-damage
component at Rare would therefore be 145 before those other bonuses.

## Verified source damage records

Values below are the wiki's listed raw damage or ordinary trait increments,
not measured Styx outcomes. They exclude critical averages, character gear,
special upgrade attacks and status damage unless explicitly stated. Linked
ability pages were accessible through their indexed contents. Contradictions
and missing values remain visible.

| Source ability | Raw damage and unit | Ordinary damage increments and qualification |
| --- | --- | --- |
| [Phantom Needles](https://hot.fandom.com/wiki/Phantom_Needles) | 50 per needle hit | Sharpness +20%; Power +10 flat. Spin affects critical bonus, not base hit damage. |
| [Arcane Splinters](https://hot.fandom.com/wiki/Arcane_Splinters) | 100 per fresh splinter hit | Power +30% damage with −10% Force. Damage decays with age; the table lists −25% per second but its precise Force interaction is unclear. |
| [Astronomer's Orbs](https://hot.fandom.com/wiki/Astronomer%27s_Orbs) | 25 per orb contact | Mass +30% damage/−10% range; Density +15% damage and critical bonus/−10% radius; Material +5 flat. Do not add Electrified Orbs' separate lightning component at base. |
| [Lightning Strikes](https://hot.fandom.com/wiki/Lightning_Strikes) | 300 per strike | Intensity +15% damage/critical bonus and −5% radius; Charges −10% damage for +15% multistrike; Capacity +120 flat/−30% effect chance; Repercussion −60 flat/+60% Spark chance. The listed 384 average already includes critical weighting and is not the base. |
| [Flame Strike](https://hot.fandom.com/wiki/Flame_Strike) | 200 per raw hit before charge or critical resolution | Mighty +20% damage; Deadly changes critical bonus; Overpowered +20% charge multiplier. Burn is separate and its raw DPS was not established here. |
| [Frost Avalanche](https://hot.fandom.com/wiki/Frost_Avalanche) | 100 per ice projectile hit | Impact +20% damage; Force +10% damage, Force and range. Four emitters do not turn 100 into per-hit damage of 400. |
| [Hailstorm](https://hot.fandom.com/wiki/Hailstorm) | 500 per main satellite impact, as listed | Ice +30%; Updraft +75 flat main-impact damage and +15 flat spike damage, plus Frost chance. The relationship between 500 and movement charging is unresolved. +15 is a spike increment, not a spike baseline. |
| [Ring Blades](https://hot.fandom.com/wiki/Ring_Blades) | 100 per blade hit | Big +15% damage/+10% size; Strong +25% damage/+5% spread; Cruel +10 flat and +0.2 base critical bonus. |
| [Transfixion](https://hot.fandom.com/wiki/Transfixion) | 100 for the first projectile hit | Deadliness +10 flat/+20% reach. Later-hit retention conflicts between 70% in the table and 66.6% in prose. Ordinary values come from the consolidated trait table; do not silently resolve the retention discrepancy. |
| [Dragon's Breath](https://hot.fandom.com/wiki/Dragon%27s_Breath) | 100 direct damage for the fire wave | Incineration +100 flat/−0.10 base Burn chance; Agony −20 flat/+20% base attack speed. No verified repeat-hit interval establishes wave DPS. |
| [Radiant Aura](https://hot.fandom.com/wiki/Radiant_Aura) | 3,000 shared damage per pulse, every three seconds | Focus +40% damage/−10% radius; Blessing +10% damage with cadence/area; Force +20% damage; Might +600 flat; Haste −300 flat for cadence. The budget is divided among affected enemies. |
| [Clay Golem](https://hot.fandom.com/wiki/Clay_Golem) | 200 per punch; 100 listed roll damage | Power +20%; Devastation +30 flat/+10% attack area/−2 seconds roll duration. Roll damage growth and timing conflict between prose and tables; do not choose an allegedly verified roll DPS. |
| [Meteor Strike](https://hot.fandom.com/wiki/Meteor_Strike) | 150 per explosion before critical damage | Impact +20%; Fusion +25 flat and larger radius for reduced multistrike; Shower −15 flat/−15% radius for +50% multistrike. Emission count conflicts; do not assume a verified salvo total. |
| [Kugelblitz](https://hot.fandom.com/wiki/Kugelblitz) | 100 orb damage; 20 per shockwave pulse | Current +10 flat. Its distribution across the two components is not specified. The pulse interval is missing; no verified DPS. High Voltage's 150 is upgrade-only damage. |
| [Arcane Rift](https://hot.fandom.com/wiki/Arcane_Rift) | 0 while armed; 100 on timed detonation or 200 on player-touch detonation | Blast +10%; Concentrate +20% damage/critical chance for less radius; Frequency −20% damage for more rifts; Bloat −30% damage for larger blasts. The two detonation outcomes are alternatives, never an automatic 300 total. |
| [Spirit Warrior](https://hot.fandom.com/wiki/Spirit_Warrior) | 100 per sword hit per warrior | Strength +20%; Dashing adds 50 flat to dash damage, whose starting damage is not supplied. Do not add that 50 to ordinary sword hits. |
| [Morning Star](https://hot.fandom.com/wiki/Morning_Star) | Main table: 100 per head hit, multiplied by Force starting at 1.00 | Spikes +10 flat; Weight +0.1 base Force; Enchantment +10% damage alongside other stats. An unlabeled second table says 120; its component is unresolved. |
| [Spectral Fists](https://hot.fandom.com/wiki/Spectral_Fists) | Unresolved: general table 230; left/right fist tables 250 each | Power +20%; Conversion +20% base fist damage and −20 flat to other abilities. Adaptation converts speed/count bonuses into damage. Do not sum both fists or silently select 230 versus 250. |
| [Confetti Cannon](https://hot.fandom.com/wiki/Confetti_Cannon) | 100 projectile; 100 explosion | Damage +30%/−10% range; Base Damage +10 flat. Components are not verified as a guaranteed combined 200 on each enemy; tick/DPS details are missing. |
| [Kick Bass](https://hot.fandom.com/wiki/Kick_Bass) | 100 per wave attack | Damage +20%; Range trades −10% damage for reach. Four emission regions do not establish 400 per target. |
| [Killer Riff](https://hot.fandom.com/wiki/Killer_Riff) | 50 per projectile; successive-hit modifier 0.80 | Damage +20%; critical bonus is separate. Three multistrikes are three shots, not a 150-damage individual shot. |
| [Mosh Pit](https://hot.fandom.com/wiki/Trait#Mosh_Pit) | Not verified | Damage +20%; Power +10 flat and +0.1 base critical bonus; Close Up +50% damage/−1 m reach. Ordinary traits are known despite the missing base table. |
| [Pyrotechnics](https://hot.fandom.com/wiki/Trait#Pyrotechnics) | Not verified | Damage +20%; critical bonus affects criticals separately. No verified base Burn or direct-hit DPS. |
| [Wall of Death](https://hot.fandom.com/wiki/Trait#Wall_of_Death) | Not verified | Damage +20%; Range −20 flat for reach; High Damage +50%/−0.6 m reach. |
| [Enlightenment](https://hot.fandom.com/wiki/Enlightenment) | No raw damage table recovered | Divine Wrath +20%; Manifold Wisdom +15% damage/Force. Additional Mastery and Damage rows have unresolved rank-table inconsistencies. |
| [Prismatic Cascade](https://hot.fandom.com/wiki/Prismatic_Cascade) | No raw hit/reaction damage recovered | Arcane Might +20%. Primal Potency +15% is global Effect Strength according to the note, not direct projectile damage. A Styx version must explicitly define its scope. |
| [Undergrowth](https://hot.fandom.com/wiki/Undergrowth) | No raw damage/tick or complete growth formula recovered | Pain +20% damage. Growth strengthens the vines; no numerical formula has been verified. |

The [consolidated trait table](https://hot.fandom.com/wiki/Trait) supplies the
ordinary increments absent from Transfixion's individual trait section. Source
rank IX/X doubling is not part of the Common increment and must not be applied
on top of Styx rarity and ranks.

## Mapping numbers into Styx

Use one primary numerical reference for each component. Do not stack multiple
source abilities' raw damage merely because they all inspired a visual.

| Styx component | Primary source anchor |
| --- | --- |
| Wild Hunt original arrow | Phantom Needles: 50 per arrow; existing splitting is a separate fraction of its captured parent hit. |
| Divine Reprisal bolt | Arcane Splinters: 100 initial hit; explicitly define any lingering-hit budget. |
| Stone Ward rock | Astronomer's Orbs: 25 per contact; keep approved contact behavior and stone-count limits. |
| Thunderbolt and Olympian Tempest strike | Lightning Strikes: 300 per strike; preserve differing cadence and target roles. |
| Searing Brand direct strike | Flame Strike: 200 before its separately defined ready-state charge; keep Burn separate. |
| Frozen Spikes eruption component | Frost Avalanche: 100 per eligible hit; do not multiply by visual spike count. |
| Eternal Winter main impact | Hailstorm: 500 listed impact; explicitly author the Styx charge relation rather than claiming the missing source formula. |
| Moon Scythe outgoing blade | Ring Blades: 100 per eligible hit; existing return and Twin Moons multipliers remain separate. |
| Riptide first lance hit | Transfixion: 100; retain or explicitly define later-hit attenuation rather than guessing between contradictory source values. |
| Ember Fan and Tidal Wave direct wave | Dragon's Breath: 100 raw; preserve each Styx damage type, cast cadence and travel/impact budget. |
| Sacred Ground offensive pulse | Radiant Aura: 3,000 total shared across eligible targets; never 3,000 per enemy. Healing retains separate existing rules. |
| Deluge rain landing | Meteor Strike: 150 per landing; do not inherit guaranteed criticals or assume every landing hits the same enemy. |
| Static Field storm core | Kugelblitz: 20 per offensive pulse. The source's separate 100 contact component is not automatically another free hit. |
| Stolen Time rift | Arcane Rift: 100 expired or 200 deliberately triggered; never both from one rift. |
| Clay Guardian, only if added | Clay Golem: 200 melee/100 roll contact, with an explicitly specified Styx roll model. |
| Chained Star, only if added | Morning Star main head table: 100 before its documented source-specific modifiers. |

Retained powers without a directly adopted damage component keep their current
Common raw damage while receiving verified source-derived ordinary damage
upgrades. A behavioral reference alone does not authorize changing every
working summon to 100 damage. In particular, Retaliation's Spectral Fists
reference is numerically contradictory; Pestilent Bloom's Undergrowth reference
has no verified raw baseline. Preserve their current raw anchors as explicit
exceptions, use the verified +20% ordinary damage tracks, and record the missing
evidence. Do not invent source numbers or silently use a different ability's
damage to fill the gap. Existing healing and weapon baselines are outside this
numerical transplant unless another explicit requirement changes them.

## Tradeoffs and discrete effects

Record flat damage and percentage damage as different modifier types. Retain
the source's signed drawback and scope; a −20 flat penalty is not −20%.
Specify how ranks and rarity affect each benefit and penalty using existing
track conventions. Validate every legal rank/rarity pair. A linear signed
formula that reaches zero or negative damage, duration, range or interval must
not ship; use an explicit bounded profile or appropriate track rank limit,
and show its actual outcome. Do not hide a no-op purchase behind a clamp.

Added projectiles and summons remain counts, with their own explicit rules.
Never turn an existing +1 fixed behavior into 2.1 actors by applying the quality
factor indiscriminately. Retain existing fixed upgrades and their rarity
exceptions, integer count handling, caps, prerequisites and exclusions. Where
a new track deliberately uses accumulated fractional count, document delivery
and test it. Do not import source rank doubling, equipment bonuses or special
upgrade attacks as free base components.

Keep an explicit per-component ledger: source value and URL; Common anchor;
unit; rank curve; rarity application; projectile/contact/target count; tick or
cast interval; status damage; critical behavior; tradeoffs; inherited upgrade
modifiers; final whole-number UI value. All 38 powers need coverage, including
an explicit retained-baseline exception where appropriate.

## Required validation

Check the ledger against runtime and tooltip results at every allowed rank and
all five rarities. Cover flat versus percent, parent versus upgrade rarity,
signed tradeoffs, fixed behaviors, shared budgets, count scaling, criticals,
status refresh and Echo. Measure single-target, pack and late-run outcomes at
equal investment across all four characters. Record outliers before any
balance adjustment; do not silently replace the approved source baseline with
the earlier arbitrary percentage suggestions. This document supplies starting
numbers and a reproducible scaling contract, not a claim of balanced results.

Ordinary Upgrades are in scope now. New major Evolutions remain deferred.

## Runtime ledger added September 30, 2026

The [mastery delivery ledger](Validation-MasteryMotion.md) records the applied
Moon Scythe, Ember Fan, Frozen Spikes and Searing Brand Common anchors,
normalized legacy rank curves, separate statuses, captured Echo delivery and
the bounded Searing charge formula. It also records Pestilent Bloom's retained
raw damage exception, eight-pulse budget and changing living footprint.
The [current upgrade matrix](PowerUpgradeCoverage.md) lists the two new ordinary
families on all 38 parents, including the signed two-rank wave tradeoff.
The native numerical suite exports the complete [rank and rarity ledger](PowerNumericalLedger-0.22.0.csv)
from the shared runtime helpers, with all 38 components and all 76 new tracks.
The [integrated validation](Validation-PowerRetrofit.md) and
[measured balance snapshots](Balance-PowerRetrofit.md) record results and limits.
