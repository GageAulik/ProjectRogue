# Mastery balance: final validation

September 15, 2026. Final gameplay binary: Build10; SHA256
`75E31493849F28D7632E58A767CAFECDBA2E24D54EF591B05D41E4474B14CAFD`.
All four configured veteran simulations completed cleanly. The same gameplay
passed all 151 native tests with zero failures or warnings.

## Method and scope

Each final attempt used seed 131071, the real 900-second encounter schedule,
normal combat/loot/XP/upgrade rules, a fixed 60 Hz engine step, the quest tracker,
and its own transient account. Each **configured veteran** began at permanent
character level 25 with level-15 gear, ten difficulty ranks and exactly 100
configured completed quests (+25% XP). Gear was selected from 96 deterministic
Rare-or-better candidates through normal equip rules, and legal talents were
purchased. These starting profiles are explicit fixtures, not earned gameplay.

Raw results: `Saved/Validation/MasteryBalance10/AllResults.json`. That directory
also contains the four logs, process records and binary hash. Detailed text
reports are inside each `*VeteranUser/Saved/Validation/ChronicleBalance/` folder.
This is one seed with automated choice/movement priorities, not a player win-rate
estimate. Concurrent tests and packaging make wall time unsuitable as a clean
performance benchmark.

## Final outcomes

Boss time starts at its actual 900.008-second arrival and excludes victory loot
collection. All four fights reached phase three and showed all five attack
patterns. Every attempt stayed within six acquired powers while taking weapon
upgrades and additional passives.

| Character | Outcome | Boss combat | Run level | Actual health damage | New quests | Final account XP bonus |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Hecate | Victory | 68.000s | 78 | 1,710,364 | 7 | +26.75% |
| Fallen Hoplite | Defeat; boss 0.63% HP left | 98.326s | 77 | 1,705,660 | 3 | +25.75% |
| Atalanta | Victory | 83.279s | 90 | 1,691,688 | 1 | +25.25% |
| Keiana | Victory | 49.304s | 78 | 1,689,091 | 3 | +25.75% |

All three victories fall within the requested 45–90-second strong-build target.
The Hoplite's longer encounter ended with only 3,383 boss HP remaining. These
results support a substantially harder encounter with meaningful attack cycles;
they do not establish equal difficulty across characters. Total received health
damage was 317 for Hecate, 1,120 for the Hoplite, 847 for Atalanta and 567 for
Keiana, including damage recovered through healing.

## Earlier earned-progression reference

Build08 used the final boss health and summon-piercing projectile rules, but
predated the final Spear Impale isolation and Staff Resonance scaling fixes.
Its Hecate retry used only rewards from two fresh attempts: permanent level 5,
three completed quests and actually recovered gear. It survived to the boss,
then lost after 40.173 seconds with the Warden at 18.1% HP. It dealt 1,137,597
actual health damage, completed 18 additional quests, and ended at 21 total
quests (+5.25% XP). This is useful early-progression evidence, explicitly not a
final-binary retest. Raw data: `Saved/Validation/MasteryBalance08/AllResults.json`.

The fresh Hecate attempts each completed two quests and died near four minutes.
Earlier Build03 fresh runs across all four characters completed two to six
quests. Those historical attempts have separate reports and are not substituted
for final-binary fresh-profile coverage.

## Mastery budgets and remaining limits

Final weapon contributions were Staff 1,003,806; Spear 1,183,106; Bow 1,575,352;
Sword 1,661,192. The three victorious weapons therefore satisfy the numerical
750,000 damage, 40% contribution, ten difficulty ranks and Warden-victory
conditions. Some of their quest receipts were already present in the configured
starting account, so this is not a claim that each was newly unlocked.

Independent sources were much smaller: Hecate's Asphodel Legion dealt 251,491
and the Hoplite's Alpha Pack 289,091, while most others remained below 150,000.
Neither met the standard tier-two 20% contribution requirement in these
weapon-focused builds. The 50,000 first tier is reachable, but the final sample
does **not** prove every independent power's 250,000/750,000 mastery attainable.
Dedicated power builds and additional seeds/difficulty profiles remain the next
balance checks; the current bot favors basic-attack gear and weapon upgrades.
Reactive powers have separate, lower catalog targets to reflect their trigger
limits. No further tuning was made from this single final sample.
