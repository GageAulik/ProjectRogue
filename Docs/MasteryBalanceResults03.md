# Mastery balance: Build03 measurements

Recorded September 15, 2026 with run seed 131071, fixed 60 Hz engine simulation,
NullRHI and `-RogueQuestAudit`, using isolated transient accounts. Raw results:
`Saved/Validation/MasteryBalance03/AllResults.json`; each character's log is in
the same directory. All nine attempts finished cleanly. These are automated
attempts, not human playtests or a multi-seed balance distribution.

Build03 predates the larger Warden health budget and the correction that limits
basic-attack affixes to basic attacks. It also carried only collected gear and
currency into retries, not permanent XP or cumulative quests. These results
must not be presented as validation of the final Build04 progression balance.

| Character / build | Profile | Result / seconds | Level | Actual health damage | New quests | Max powers |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Fallen Hoplite | Fresh | Defeat / 318.17 | 20 | 38,823 | 4 | 6 |
| Fallen Hoplite | Earned gear retry | Defeat / 178.45 | 13 | 14,528 | 3 | 4 |
| Hecate / skeleton priority | Fresh | Defeat / 251.48 | 17 | 27,189 | 2 | 6 |
| Hecate / ghost priority | Fresh | Defeat / 248.10 | 16 | 25,964 | 2 | 4 |
| Hecate / ghost priority | Earned gear retry | Victory / 909.27 | 74 | 856,865 | 21 | 6 |
| Atalanta | Fresh | Defeat / 163.42 | 9 | 11,067 | 2 | 2 |
| Atalanta | Earned gear retry | Defeat / 208.58 | 14 | 17,126 | 2 | 4 |
| Keiana | Fresh | Defeat / 476.43 | 29 | 88,044 | 6 | 6 |
| Keiana | Earned gear retry | Defeat / 679.00 | 47 | 307,985 | 14 | 6 |

The Hecate victory completed 21 of 222 quests, producing the expected +5.25%
account XP bonus. Fresh attempts earned two to six quests. No observed attempt
exceeded six acquired powers; all selected between two and fourteen weapon
upgrade ranks without using those slots.

## Actual source budgets

The Hecate victory attributed 290,976 damage to Shades of Styx, 191,826 to
Asphodel Legion, 165,146 to the staff basic attack, 80,975 to Undertow, 64,980 to
Cinder Trail, 44,934 to Riptide, 15,802 to Hex Pulse and 2,226 to Retaliation.
The strongest Keiana attempt attributed 93,868 to the sword and 59,441 to
Shades; its next sources each contributed approximately 19,000–46,000.

The 50,000 first-tier mastery threshold is above all fresh first-attempt sources
in this sample, yet reachable in successful builds. A 250,000 contribution is
numerically reachable on an ordinary-difficulty army build, but that does not
qualify its higher-tier achievement: that tier also requires difficulty ranks
and a finished run. No source reached 750,000. Its feasibility still requires
dedicated higher-difficulty builds; total run damage must not be confused with
damage attributed to one power.

## Boss finding and resulting change

The sole completed Warden fight lasted only 9.264 seconds after its 900.008-second
arrival. It reached phase three but showed only two distinct attack patterns.
The assembled army overwhelmed the former 34,875-health boss. This does not meet
the requested harder, readable boss encounter.

Build04 therefore raises the fixed base health to 18,000 and fixed Warden stage
multiplier to 3.0, resulting in approximately 128,769 health at minute fifteen
before optional difficulty. This does not depend on player DPS. Warning times,
escape lanes, damage rules and ordinary-enemy projectile patterns are unchanged.
An updated full run must measure the result before claiming the boss is balanced.
