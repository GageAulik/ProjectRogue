# Fractional balance: exploration distances and weapon pacing

Implementation baseline: the October 2, 2026 `0.25.2-passage` working source,
which was compiled and reviewed but not packaged. The last published binary is
`0.25.1-refinement` at `bc3e50017a06f58046037886bd9159dc6ca845e7`.
The figures below compare against the working source immediately before this
pass, not against that older binary.

## Chapter III placement

“200% farther” means three times the previous signed distance along the bridge.
Lateral offsets are unchanged, so discoveries stay on reachable courts rather
than moving over the water. Court centers move with the discoveries. The
uninterrupted central deck, recurring outer courts, finite reward counts and
thirty-minute Aeacus event remain unchanged.

| Objective | Previous X | New X | Unchanged Y |
|---|---:|---:|---:|
| Western exploration Power Scroll | -7,680 | -23,040 | 0 |
| Eastern exploration Power Scroll | 7,680 | 23,040 | 0 |
| Western guarded Divine Spark | -36,864 | -110,592 | 0 |
| Eastern guarded Divine Spark | 36,864 | 110,592 | 0 |
| Memorial Brazier 1 | -18,432 | -55,296 | 1,160 |
| Memorial Brazier 2 | 4,608 | 13,824 | -1,160 |
| Memorial Brazier 3 | 19,968 | 59,904 | 1,160 |
| Funerary Alcove 1 | -12,288 | -36,864 | -1,160 |
| Funerary Alcove 2 | 9,216 | 27,648 | 1,160 |
| Funerary Alcove 3 | 16,896 | 50,688 | -1,160 |
| Optional guardian court | -6,144 | -18,432 | 0 |
| Shrine 1 | -3,072 | -9,216 | 440 |
| Shrine 2 | 12,288 | 36,864 | -440 |
| Spring | 4,608 | 13,824 | 1,080 |

Both chalices still have five persistent guardians. Their home positions,
presentation streaming, markers and routes derive from the same relocated
reward records. Defeated guardians remain defeated; surviving guardians keep
their recorded health. Timed champion Scrolls remain at actual death positions.
This pass does not move the champions, change their independent timing or add
new Scrolls. Exploration and encounter Scrolls still total six.

The finite site ledger uses the new logical chunk coordinates for each new run;
there are no duplicate rewards at the old positions. Sites reconstruct at their
new position after streaming and world rebasing.

## Travel feasibility and limits

The added `FractionalBalanceObjectiveRoutesAndTravelBudget` engine test builds
the real reward records, uses `RogueCausewayWorld::Route` between all fourteen
fixed objectives, verifies every segment at a 48-unit standing radius, and
solves the shortest open tour over those routes from spawn. It also verifies
that champion death drops do not receive the placement multiplier.

An independent geometry calculation predicts an all-objective route of
**347,876.212 units**. Engine-test output is the authoritative confirmation;
these are travel-only calculations, not successful gameplay runs.

| Character | Ordinary speed | +50% sustained speed | First chalice: ordinary / invested | All objectives: ordinary / invested |
|---|---:|---:|---|---|
| Fallen Hoplite | 283.5 | 425.25 | 6:30 / 4:20 | 20:27 / 13:38 |
| Hecate | 283.5 | 425.25 | 6:30 / 4:20 | 20:27 / 13:38 |
| Keiana | 297 | 445.5 | 6:12 / 4:08 | 19:31 / 13:01 |
| Atalanta | 310.5 | 465.75 | 5:56 / 3:57 | 18:40 / 12:27 |

Speeds include the existing 0.675 movement pacing factor. “Invested” is the
existing sustained movement limit, not an assumed early-run loadout. Neither
column includes dodges, temporary speed buffs, enemies, slowdown, interactions,
guardian fights, movement mistakes or reward-screen pauses.

Visiting both opposite chalices requires at least 331,776 travel units even if
every other discovery is skipped. A deliberately generous lower bound grants
Atalanta maximum sustained and temporary speed continuously, plus a free
300-unit dodge every minimum 3.5-second recharge without subtracting walking
distance during that dodge, and a free initial dodge. Even then, reaching both
takes at least **9:00**. Thus collecting every major exploration reward within
five minutes is impossible under the ordinary movement rules. The first Spark
alone is still reachable sooner with strong movement investment.

At ordinary uninterrupted walking speed, the complete route leaves approximately
9:33–11:20 before the boss for fighting, interaction and detours. Both chalices
alone leave approximately 10:30–12:12. This establishes geometric feasibility,
not a guarantee that a build can defeat both guardian groups in time after the
damage reductions. Human playtesting must measure combat delays and the risk of
crossing the bridge twice. The exact requested distance multiplier is retained.

## Basic weapon intervals

Character pacing is applied once by `ARogueHero::ApplyWeaponProfile` when given
the active stable character identity. Live attacks, equipment comparisons and
the embark summary all use this same resolver. The pure geometry-only overload
remains available for callers that intentionally do not resolve a character.

| Character / default weapon | Previous unmodified interval | New interval | New attack rate |
|---|---:|---:|---:|
| Fallen Hoplite / Spear | 0.7200 s | 0.9600 s | 75% |
| Hecate / Staff | 1.0800 s | 2.1600 s | 50% |
| Atalanta / Bow | 0.4464 s | 0.8928 s | 50% |
| Keiana / Sword | 0.6120 s | 1.2240 s | 50% |

These clean baseline intervals exclude starting equipment, talents and run
upgrades. Actual intervals retain all existing modifiers, including
Earthsplitter's longer cycle. Existing attack-speed improvements preserve their
relative benefit. The technical 0.001-second timer safeguard still applies.

Source stats are never overwritten with the new character multiplier, preventing
double application during refresh or preview. Autonomous power cooldowns,
summon attacks, movement, dodge timing and damage per hit are unchanged by this
weapon rule. Weapon-triggered powers inherit the slower event frequency
naturally; their damage receives no second weapon penalty.

Development automation may pass `-RogueLegacyWeaponPacing` to suppress only the
new character interval multiplier. This supplies an Ascension-only comparison
arm alongside the combined-change audit. The switch is enclosed in
`WITH_DEV_AUTOMATION_TESTS` and does not exist in shipping gameplay; ordinary
regression tests run without it and exercise the new rates.

Attack anticipation and release remain synchronized with the existing short
animation durations. The longer cycle adds time between attacks instead of
stretching the animation into a frozen pose.

## Validation coverage

- `ProjectRogue.Balance.WeaponCyclesSecondariesSharedChainsAndTalentRoutes`
  now checks exact live pacing for all four characters, repeated-query
  stability, source-stat preservation, UI/live agreement, independent power
  cooldowns, and every real named weapon through equipment transactions.
- `ProjectRogue.Causeway.World.FractionalBalanceObjectiveRoutesAndTravelBudget`
  checks the actual relocated records, all finite discoveries, safe routes,
  collection travel bounds and unmodified champion drop placement.
- Existing Causeway world tests now use the new chalice, guardian and Spring
  positions, retaining streaming, world rebase, real guardian kills and
  one-time reward checks.

The coordinating validation run records compilation and test outcomes. No
packaged game was launched by this work.
