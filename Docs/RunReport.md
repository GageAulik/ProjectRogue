# Run chronicle and damage attribution

`URogueRunReport` belongs to the active game mode. It starts after the run identity and seed are chosen, and freezes after all final rewards have been calculated. The results UI and clipboard export read detached value snapshots. Returning to the sanctuary, changing equipment, another damage event, or a duplicate end-run call cannot alter a finished report. Starting the next run clears the previous in-memory ledger. Recording itself never changes a player save or accesses the network; optional playtest delivery consumes the completed detached report separately.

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

## Structured playtest recording — October 6, 2026

`BuildTelemetryJson()` returns a fresh JSON tree only after the report freezes.
The transport adds schema, machine, build and consent metadata around this pure
report. Death (`defeat`) and successful level completion (`victory`) are the only
automatic submission triggers. A living exit remains `retreated` locally.

The report contains run identity, initial difficulty selections, initial and final
equipment, full numerical affix rolls with stable IDs, talent ranks, acquired
power and upgrade ranks/rarities, selected Evolutions, combat stats, healing totals,
boss engagements and recovered equipment. Gear instance UUIDs are separate from
base, named-item and special-effect identities. Display descriptions never serve
as numerical measurements. Effective combat-stat snapshots can include temporary
or conditional bonuses active at their sample time.
The stable fatal source is also retained in `run.fatal_source_id`, independently
of the timeline cap.

The timeline records actual offered cards, old/new ranks and rarities for committed
selections, successful rerolls/locks/banishes, Scroll opening and consumption,
Spark unsealing/collection, Evolutions, world-site choices, objective start/outcome,
shrine expiration, collected gear, run levels, and boss first-damage/defeat times.
Opening a Scroll is distinct from consuming it. Cancelled or rejected purchases
never become committed upgrades. Generic milestone `value` is the new run level,
choice ID, collected count, encounter target count or elapsed encounter seconds,
according to its event kind. Site IDs combine the stable site kind and logical
site key; they are not continuous player-position samples.

Damage is aggregated locally into 15-second run-time buckets per source. Committed
build changes close active buckets and advance `build_revision`; the final bucket
closes at the frozen run duration. Windows contain actual Life removed, separately
measured shield absorption and overkill, critical-hit counts, damage type, delivery
tags, and ordinary/elite/boss target categories. A hit means a resolved attributed
damage contribution, not a cast: one split-source bleed contact may contribute one
hit to each source. Delivery tags overlap and must not be summed as independent
damage. Shield-breaking overflow is not Life damage or Life overkill. Damage held
back by a boss phase floor is not counted as overkill unless it exceeded the
target's entire remaining Life. Shield-first boss engagements use the same stable
boss ID as later Life hits.

Combat stats are sampled on the first damage contribution in each 15-second bucket
and after committed build changes, with no additional game ticks or random draws.
The sample timestamp is explicit. These samples are context, not measurements of
buff uptime. Cast counts, active seconds, target uptime, status uptime and continuous
positions are unavailable and are named in `capture.missing_measurements`; nullable
metrics remain null. Unknown shield/critical/overkill measurements from older
report callers remain null rather than being invented as zero. Post-upgrade damage
still includes attacks already in flight and is not isolated causal upgrade DPS.

The recorder retains at most 1,024 timeline events, 128 KiB of serialized event data,
128 active damage sources, and 2,048 closed windows. Each event data object is limited
to 4,096 characters. Incoming-damage/stat samples leave room for 128 important events
and 32 KiB of event data. Boss engagements and exported recovered gear have limits of
128 and 256 respectively. `capture.truncated` and explicit dropped counters report
lost detail; aggregate run damage, healing and incoming damage remain independent of
window/event limits. Do not interpret missing windows as zero damage. The local
chronicle retains its existing total and recent-fatal-hit behavior.

`ProjectRogue.Telemetry.WindowsAndCaptureBounds` verifies bucket/build boundaries,
shield-only contacts, null measurements, caps and detached event data.
`ProjectRogue.Telemetry.DetachedStructuredSnapshot` checks start/end snapshots,
canonical run identity, frozen JSON, and preservation of the gameplay random stream.
`ProjectRogue.Telemetry.DenseCounterBenchmark` processes 200,000 contributions
across 64 sources, verifies exact aggregates and bounded storage, and reports
microseconds per contribution without rendering or network work. Timing is
reported rather than asserted against a machine-dependent threshold.
