# Sparse talent arrows and fixed character layouts

The September 12 follow-up replaces the dense automatic connector network with four deliberately authored downward arrows per character. Each arrow crosses one empty cell in the same column, with its source directly above the gap and its target directly below it. There are no connectors between ordinary adjacent rows.

Each character keeps 36 talents, five columns and eight tiers. The first and last rows contain five talents. Four internal gaps give each character a distinct, fixed silhouette; nothing is shuffled on opening the screen. The production catalog stores these placements in `Layouts[4][8][5]` and the mandatory source/target pairs in `ArrowPairs[4][4][2]`. A local index changes placement only: stable talent IDs, icon indices, rank maxima, names and effects are unchanged.

## Fixed gap positions

Rows and columns in this table are one-based, counted from the top left. Each cell contains one large downward arrow, not a talent.

| Character | Empty cells |
| --- | --- |
| Fallen Hoplite | Row 2 / column 1; row 4 / column 4; row 6 / column 2; row 7 / column 5 |
| Hecate | Row 5 / column 5; row 6 / column 1; row 6 / column 4; row 7 / column 2 |
| Atalanta | Row 2 / column 5; row 3 / column 2; row 6 / column 1; row 7 / column 3 |
| Keiana | Row 4 / column 5; row 6 / column 2; row 6 / column 4; row 7 / column 1 |

The catalog keeps graph coordinates at 168 units per column and 140 per tier. Arrow sources and targets are separated by exactly two tiers, so the entire span passes through the intended blank cell.

## Mandatory sequences

Every listed source must reach its maximum rank before its target can be purchased. All targets also require their global earlier-tier investment. These are the only prerequisite relationships.

| Character | Source → target | Mechanical purpose |
| --- | --- | --- |
| Fallen Hoplite | Bronze Discipline → Colossus Drill | Basic attack damage supports the larger attack area and reach while the target trades away attack speed. |
| Fallen Hoplite | Shield Bearing → Anchor of Bronze | A health investment develops into a larger health/stamina build with a movement drawback. |
| Fallen Hoplite | Point First → Piercing Judgment | Attack speed advances the every-fifth-attack damage/range proc more frequently. |
| Fallen Hoplite | Measured Retreat → Counterthrust | Shorter dodge recharge creates more opportunities for the next-attack bonus after dodging. |
| Hecate | Restless Servants → Undying Host | Summon attack speed offsets the target's attack-speed drawback while it adds summon lifetime and health. |
| Hecate | First Pact → Army Commander | Summon damage offsets the target's damage drawback while it increases the summon limit. |
| Hecate | Cinder Cadence → Twin Roads | Attack speed advances the every-fourth-staff-attack extra-bolt proc more frequently. |
| Hecate | Hex Dominion → Soul Conduit | The source supplies the curse required by the target's healing trigger. |
| Atalanta | Long Arc → Silver Web | Longer chain jumps support the target's additional chains; its attack-speed drawback remains intact. |
| Atalanta | Steady Draw → Heavy Draw | Critical hit chance supports the target's critical hit damage, with its attack-speed drawback retained. |
| Atalanta | Draw and Release → Twin Trails | Attack speed advances the every-fourth-bow-attack extra-arrow proc more frequently. |
| Atalanta | Quiet Landing → Fleet Reprisal | Shorter dodge recharge creates more opportunities for the extra chains after dodging. |
| Keiana | Deep Howl → Hunter's Rush | Stamina and the target's dodge-recharge reduction develop a frequent-dodge build with a health drawback. |
| Keiana | Hunter's Sweep → Blood Moon | Attack speed advances the every-fifth-sword-attack bleeding proc more frequently. |
| Keiana | Crescent Practice → Colossus Fang | Basic attack reach develops into the actual wider-sweep keystone; its attack-speed drawback remains intact. |
| Keiana | Sure Paw → Moonlit Reprisal | Shorter dodge recharge creates more opportunities for the next-sword-attack damage bonus after dodging. |

The stable ID for Colossus Fang remains `StyxWolf.LonePredator`. The stable character identity for Keiana remains `StyxWolf`. Summon-stat sequences do not grant a summon power or promise that a limit increase immediately creates a summon.

## Purchase and validation rules

`FRogueTalentDefinition.PrerequisiteIds` now contains only mandatory arrow sources. Every source must be fully ranked. The current catalog uses one source per target; if a future target has several sources, all are required. Unlinked talents require only their tier investment, an available earned point, and the existing character/loadout checks.

`RequiredPointsSpent = Tier * 5`, using zero-based tiers, retains global breakpoints of 0, 5, 10, 15, 20, 25, 30 and 35. Only ranks spent in strictly earlier tiers count. Source completion cannot substitute for the point gate, and a sufficient total cannot substitute for source completion. Each purchase still allocates one rank. There is no global keystone count limit.

## Existing version-nine allocations

`FRogueTalentPurchase.RulesRevision` has a stable serialization default of zero. Earlier saves lack this property, so their existing receipts load as historical allocations. They retain their exact stable IDs, allocated ranks, effects, spent/available point accounting, character XP and obols. Moving a node or adding an arrow never removes an earned rank.

Historical receipts still undergo identity, duplicate, maximum-rank, zero-paid-cost and earned-point-budget validation. Changed tier/arrow requirements are not retroactively imposed on those receipts. Their current placement determines whether their ranks count toward a future tier's investment.

All newly bought or increased ranks must meet the current rules. `BuyTalent` explicitly writes `CurrentTalentRulesRevision` (1) into the purchased receipt. Increasing a historical node therefore requires its current tier gate and all current arrow sources before that receipt adopts revision 1. Native save validation enforces these same requirements for revision-1 receipts and rejects unknown rule revisions.

A paid reset removes the old receipts, returns spent points and charges the existing fee. Purchases afterward use current rules. This compatibility change needs no save-version bump, grants no extra points, and performs no additional obol refund or forced reset. The separate v5–v8 migration retains its previously validated one-time exact refund behavior.

Current-rule automation fixtures must explicitly set `RulesRevision = CurrentTalentRulesRevision` when constructing receipts by hand. An omitted/default revision intentionally models an existing historical allocation.

