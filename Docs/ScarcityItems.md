# Scarcity named equipment

This pass appends sixteen items to the ten existing named definitions. Existing
IDs, affixes, GUIDs, forge histories, loadouts and save validation remain in the
original equipment system. Character association below is a theme: weapon
families remain restricted as before, while accessories disclose their required
attack or summon instead of adding character locks.

## Catalog and art order

The table order is the row-major order of the four-by-four original icon atlas.
`RogueScarcityItems::Catalog()` and `ArtIndex()` are the shared authoring/audit
metadata. Stable named ID and special-effect ID are identical for these items.

| Cell | Theme | ID / name | Rarity | Slot | Effect |
| --- | --- | --- | --- | --- | --- |
| 0 | Fallen Hoplite | `Gatebreaker` / Gatebreaker | Unique | Spear | +40% spear damage to shields; the shield-breaking hit never spills into Life. |
| 1 | Fallen Hoplite | `AshenHeel` / Ashen Heel | Unique | Boots | Direct spear hits on enemies already below 50% Life apply a 20% slow for 1.5s. |
| 2 | Fallen Hoplite | `LastRank` / Last Rank | Legendary | Ring | +25% spear damage to a bleeding enemy at least 150 world units from the player. |
| 3 | Fallen Hoplite | `Oathplate` / Oathplate | Legendary | Armor | After actual Life loss, next direct spear hit within 3s curses one target for 3s, +10% damage taken; 6s shared cooldown. |
| 4 | Hecate | `ThreefoldWick` / Threefold Wick | Unique | Staff | Every third launched staff attack burns its first direct living target for 15% basic attack damage per second for 2s. |
| 5 | Hecate | `MourningThread` / Mourning Thread | Unique | Belt | A direct staff hit on a cursed target applies 20% basic attack damage per second as Decay for 2s; 3s cooldown. |
| 6 | Hecate | `VeilOfEchoes` / Veil of Echoes | Legendary | Head | Staff hit on an already-burning target spreads a 10%-per-second, 2s burn to at most two other reachable targets within 160 units; 4s cooldown. |
| 7 | Hecate | `ChoirmastersSeal` / Choirmaster's Seal | Legendary | Ring | A summon hit on a cursed target deals an additional Magic packet equal to 20% of that hit's pre-defense damage; 2s shared cooldown across all summons. |
| 8 | Atalanta | `FarshoreString` / Farshore String | Unique | Bow | Direct arrow hits from 450 units or farther slow by 35% for 1s; 2s cooldown. |
| 9 | Atalanta | `BriarKnuckles` / Briar Knuckles | Unique | Gloves | Critical direct arrow hit on a slowed target strikes up to two other reachable targets within 120 units for 25% basic attack damage; 3s cooldown. |
| 10 | Atalanta | `PursuersKnot` / Pursuer's Knot | Legendary | Necklace | Latest direct living arrow target becomes the one quarry for 3s. Direct acquired-power hits deal +15% damage to that target; DOT is excluded. |
| 11 | Atalanta | `DuskquiverBelt` / Duskquiver Belt | Legendary | Belt | Next direct arrow hit within 3s after a successful dodge ricochets to two reachable targets within 240 units for 25% basic attack damage; 6s cooldown. |
| 12 | Keiana | `GravetideFang` / Gravetide Fang | Unique | Sword | Every third sword attack cuts its first direct target again after 0.25s for 30% basic attack damage. |
| 13 | Keiana | `Huntscar` / Huntscar | Unique | Armor | Actual Life loss while wielding a sword strikes at most three reachable enemies within 150 units for 20% basic attack damage; 8s cooldown. |
| 14 | Keiana | `MoonpackLoop` / Moonpack Loop | Legendary | Ring | Alpha wolf hits mark one already-bleeding target for 2s. Next direct sword hit on that target gets +20% damage and consumes the mark. |
| 15 | Keiana | `RedWake` / Red Wake | Legendary | Gloves | Direct sword kill on an already-bleeding enemy prepares two strikes against other reachable targets within 160 units, each for 25% basic attack damage after 0.25s; 3s cooldown. |

## Limits and integration

- No new item heals, changes attack cadence, increases movement speed beyond the
  ordinary affix system, adds dodge charges, or acquires an independent power.
- Ordinary rolled affixes still use the existing shared formatter, item-level
  rolls, family conversions, comparisons, forge transactions and salvage rules.
- Rarity is chosen once before choosing a named member. Expanding the catalog
  changes the distribution *within* Unique/Legendary; it adds no rarity roll or
  extra drop. Base generation remains 0.9% Unique and 0.1% Legendary before
  existing difficulty weights and guaranteed minimum rarities.
- All equipment triggers share one per-run state. Duplicate copies, including
  two copies of a ring in separate positions, do not multiply an effect or its
  cooldown budget. Equipped IDs are cached when stats refresh.
- Main weapon packets carry their actual launch-volley number through flight.
  Extra projectiles, splash, melee echoes and split children cannot trigger the
  conditional item procs. Gatebreaker and Last Rank remain conditional damage
  modifiers for the spear weapon source, including its subordinate damage.
- New effect packets have `Effect.<NamedId>` attribution, no weapon/summon
  delivery tag, no statuses, no critical multiplier, and disabled equipment
  procs. They cannot trigger each other. Type bonuses/resistance and existing
  target curses apply once in the normal damage pipeline.
- Periodic burn/decay retain the existing strongest-status/non-stacking system.
  Item DOT uses its named effect source. Existing enemy/boss control resistance
  remains authoritative.
- Branches choose nearest reachable targets and use stable ID tie-breaking.
  They cannot jump through terrain. Delayed attacks retain weak enemy references,
  expire naturally if the target dies, use the gameplay clock, and clear on reset.
  No stored world coordinates require rebasing. At most eight pending hits can
  exist, above the normal maximum permitted by the two delayed trigger families.
- Gatebreaker uses the existing shield damage pool: no health spill on the hit
  that breaks a shield. Incoming damage must actually reduce Life to arm
  Oathplate/Huntscar. Invulnerable contacts and absorption do not arm them.
- An equipped accessory with a requirement can be worn by any compatible
  character, but only the named weapon/power family activates its behavior.
  The items do not create summons or grant powers as a fallback.

## Validation entry points

`ProjectRogue.Scarcity.NamedItemCatalogAndPersistence` checks the new identities,
two-of-each rarity per hero, valid equipment and forging, save/reload, and a
20,000-roll rarity sample. Four `ProjectRogue.Scarcity.*ItemEffects` tests exercise
all sixteen effects through real enemy damage/status handling, trigger exclusions,
cooldowns, target counts, attribution, delayed hits, reset and pause behavior.
The existing named-gear integration test now expects the additive catalog of
26 items / 13 weapons; its original save/forge/preview checks remain intact.

These are executable coverage definitions, not a claim that they passed. The
milestone validation report records executed results and packaged visual review.
