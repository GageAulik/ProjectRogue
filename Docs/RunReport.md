# Run chronicle and damage attribution

`URogueRunReport` belongs to the active game mode. It starts after the run identity and seed are chosen, and freezes after all final rewards have been calculated. The results UI and clipboard export read detached value snapshots. Returning to the sanctuary, changing equipment, another damage event, or a duplicate end-run call cannot alter a finished report. Starting the next run clears the previous in-memory ledger. No player save schema or network service is involved.

The report identifies the build version from `ProjectVersion`, platform, run GUID, initial seed, completion time in UTC, active character, outcome, elapsed time, level, kills, recovered obols and equipment. It snapshots the eight equipped slots, item modifiers, allocated talents and keystones, and every acquired power with rank and rarity. A living voluntary exit is labeled **Retreated**, separate from death or victory.

## What the damage numbers mean

- Only actual enemy health removed is recorded, after resistance, vulnerability and execution modifiers. Overkill, dead targets, invulnerable hits and mere visual effects add no damage.
- Primary weapon hits, chains, pierces and splash remain attributed to the weapon. Projectile splits inherit their parent's source. Individual damaging divine powers have their own rows. Summoned warriors, archers, ghosts and captains are grouped by the power/formation that created them, under Summons.
- Separate character/gear attacks, such as Crossroads Flame, Crimson Tide, Dawn Nova and Hex Pulse, are named effects. Passive bonuses to an attack remain within that attack's damage; the report does not pretend to isolate a counterfactual damage contribution from stat bonuses.
- The strongest existing bleed still wins, preserving combat behavior. When Rend and a weapon supply parts of that same bleed, each tick's actual health loss is split proportionally between their source IDs. There is one health subtraction per tick. Weaker bleed refreshes preserve the stronger effect's source and proportions. Blood Harvest multiplies both parts equally.
- Incoming damage is recorded after protection and absorption and is clamped to actual health loss. The last ten seconds, up to twelve damaging events, are retained alongside the total damage taken. The fatal source is recorded before ending the run. A fatal hit resolves before a retaliation can heal the hero or kill the boss.
- Voluntary health payments at altars/trials are costs, not incoming combat damage, and are excluded from the damage-taken total.

The clipboard export is a plain-text report with full item rolls, talent and power IDs, ranked damage contributions, recent incoming damage, and space for playtest notes. The seed helps identify encounters and random choices; player movement and timing affect outcomes, so it is not a replay guarantee.

## Verification

Two native automation tests are defined in `RogueRunReportTests.cpp`:

- `ProjectRogue.Chronicle.ImmutableRunSnapshot` checks run identity/seed, metadata, sorted aggregation, recent-hit expiry, complete detached build data, copyable text, frozen results, and reset for a new run.
- `ProjectRogue.Chronicle.ActualDamageAndBleedAttribution` exercises real enemy and hero damage paths in an isolated transient world: resistance, overkill, repeated dead hits, weighted Rend/weapon DOT, weaker refresh ownership, summon kill classification, absorption, invulnerability, fatal attribution, and actual end-run freezing.

Tests use transient profiles and cannot write a player's save. Runtime/rendered chronicle validation is documented separately. Automated checks do not replace human balance or character-feel playtesting.
