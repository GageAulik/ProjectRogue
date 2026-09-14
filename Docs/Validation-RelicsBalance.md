# Relics milestone: normal-rule simulation evidence

Recorded **11 September 2026 UTC**. The completed reports cover both playable characters: [Fallen Hoplite](../Saved/Validation/RelicsBalance/FallenHoplite/Report.json), written 05:13:29 UTC, and [Hecate](../Saved/Validation/RelicsBalance/Hecate/Report.json), written 05:14:07 UTC. These are unattended bot results, **not human playtesting or a broad balance assessment**. Current native, rendered and packaged verification is recorded separately in [Validation.md](Validation.md).

## Method

Every attempt uses seed **131071** and fixed simulation steps of **0.016667 seconds**. The bot advances the ordinary game through normal ticks, without overriding health, damage, character stats, elapsed run time or the 900-second Warden threshold. Movement, stamina-limited dodges, pickups and selections from actual offered boons use the normal gameplay paths. Each starter scenario begins with that character's starter equipment, zero purchased talents and zero obols in an isolated temporary profile.

If all three starter attempts fail to reach the Warden, the driver runs one additional Staff attempt using equipment and obols earned in those attempts. It equips improvements and buys affordable talents through ordinary progression APIs. This fourth scenario is therefore an **earned build**, not a fresh starter. Hecate required no fourth attempt because her baseline runs already reached the Warden.

The bot cancels world-interaction menus rather than selecting authored trials. It does not craft. These results do not assess trial-reward balance, forge economics or coverage of every named weapon effect. The report's wall times measure accelerated simulation execution, not rendered frame rate. Sampled health-loss totals are lower bounds when healing and damage coincide. The [driver](../Source/ProjectRogue/RogueBalanceSubsystem.cpp) and [method note](../ArtSource/Animations/BalanceValidation.md) describe the setup.

## Completed outcomes

All rows use the same fixed seed. “Gear” means items collected; “Obols” means the ordinary run reward awarded.

| Character / build | Outcome | Game seconds | Level | Kills | Gear | Obols | Dodges | Boon choices | Peak enemies |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Fallen Hoplite / starter Spear | Defeat | 392.948 | 19 | 500 | 4 | 137 | 166 | 18 | 95 |
| Fallen Hoplite / starter Bow | Defeat | 443.053 | 22 | 605 | 9 | 167 | 188 | 21 | 152 |
| Fallen Hoplite / starter Staff | Defeat | 641.654 | 33 | 1,437 | 14 | 355 | 356 | 32 | 90 |
| Fallen Hoplite / earned Staff | Victory | 945.797 | 59 | 3,791 | 49 | 939 | 632 | 35 | 129 |
| Hecate / starter Spear | Defeat | 419.858 | 22 | 625 | 5 | 161 | 153 | 21 | 64 |
| Hecate / starter Bow | Victory | 954.444 | 57 | 3,627 | 46 | 906 | 614 | 35 | 180 |
| Hecate / starter Staff | Defeat | 918.920 | 59 | 3,778 | 49 | 878 | 563 | 35 | 165 |

The Warden first appeared at **900.008 game seconds** in both victories and Hecate's Staff attempt. Both victorious runs reduced it to zero health. Hecate's Staff run ended with a recorded minimum Warden health of **4,061.544**; reaching the boss is not counted as victory. The remaining four attempts ended before the Warden appeared; their zero-valued minimum-boss-health fields are defaults, not evidence of a boss kill.

Minimum player health was **114.488** for the Fallen Hoplite earned victory and **8.786** for Hecate's Bow victory; all defeats reached zero. In table order, sampled health losses were **194.051 / 255.716 / 334.449 / 279.550 / 104.000 / 478.852 / 388.155**. Wall times were **58.072 / 67.253 / 72.683 / 127.398 / 63.547 / 155.976 / 128.230 seconds**.

## Comparison with the earlier checkpoint

The earlier [normal-rule report](../Saved/Validation/Balance/Report.json), archived in [Validation-LivingWorld.md](Validation-LivingWorld.md), used the same seed and step size for the Fallen Hoplite.

| Fallen Hoplite scenario | Previous game seconds | Current game seconds | Outcome in both |
| --- | ---: | ---: | --- |
| Starter Spear | 429.273 | 392.948 | Defeat |
| Starter Bow | 506.037 | 443.053 | Defeat |
| Starter Staff | 570.422 | 641.654 | Defeat |
| Earned Staff | 970.640 | 945.797 | Victory |

Spear and Bow survived less time in this sample; Staff survived longer, and the earned Staff victory finished earlier. Hecate's starter Bow victory is a new observed outcome. These are useful follow-up cases for multiple seeds and human playtesting. A shared seed does not preserve identical encounters or rewards when mechanics, animation timing and random-number consumption change between builds. These results do not isolate the cause of a difference, establish a general weapon ranking or justify tuning from one bot attempt.

## Player-profile integrity

At **05:20:26 UTC**, the normal packaged profile and the [BeforeRelicsMilestone backup](../Saved/Backups/BeforeRelicsMilestone/ProjectRogue_Profile_01.sav) were byte-identical: **102,119 bytes**, SHA-256:

```text
CDABF6675A56ADCF16BDD4D8872AC61EC19843D4CD8AD836C9AACD77A9796105
```

The checked active file was `Packaged/Windows/ProjectRogue/Saved/SaveGames/ProjectRogue_Profile_01.sav`. This is a dated preservation check before subsequent ordinary play or migration changes that file. Separately, [AutomationRelicsFinal.log](../Saved/Logs/AutomationRelicsFinal.log) at 05:15:04 UTC records successful isolated migration of the actual v3 snapshot with **112 items, 39 obols and 1,015 obols of paid talent investment**. The [native report](../Saved/Validation/AutomationRelicsFinal/index.json), created 05:15:13 UTC, records **25 passed, 0 failed, 0 warnings**. Those migration checks operated on a copy rather than the active player profile.
