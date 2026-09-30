# Mastery balance: Build05 intermediate retest

September 15, 2026; seed 131071; fixed 60 Hz engine simulation with the quest
tracker enabled and isolated transient profiles. The Strength correction is
included. Raw results are `Saved/Validation/MasteryBalance05/AllResults.json`.

| Hecate profile | Result / seconds | Run level | Actual damage | Starting / new quests | Boss duration |
| --- | ---: | ---: | ---: | ---: | ---: |
| Fresh, skeleton priorities | Defeat / 251.48 | 17 | 27,189 | 0 / 2 | Not reached |
| Fresh, ghost priorities | Defeat / 248.10 | 16 | 25,964 | 0 / 2 | Not reached |
| Actual earned progression retry | Victory / 916.07 | 71 | 948,882 | 3 / 18 | 16.062s |
| Configured veteran | Victory / 914.85 | 80 | 1,347,317 | 100 / 6 | 14.846s |

The actual retry started at permanent character level 5, using only baseline
run rewards and deduplicated cumulative quest progress. It ended at permanent
level 18. Its damage sources were Shades 332,381; Asphodel Legion 220,357; staff
158,409; Ossuary Archers 101,975; Undertow 45,052; Pestilent Bloom 39,475; Hex
Pulse 20,556; Moon Scythe 16,910; Rend 13,767. The Warden showed every attack
pattern and reached phase three, but still died too quickly.

The configured veteran started at permanent level 25 with level-15 gear, ten
round-robin difficulty ranks and exactly 100 configured quest completions. It
ended at permanent level 31. Staff attacks contributed 914,259 actual damage;
no individual independent power reached 100,000. This proves a high single
weapon damage budget, not the attainability of every 750,000-power mastery.
Only 74.7 health damage was received in that run, versus 420.4 in the earned
retry. Both respected the six-power maximum.

## Decision from these measurements

The intermediate 18,000 base / 3.0 stage boss budget remained insufficient.
The next build uses a fixed base of 54,000 and the same stage multiplier, with
Warden projectiles continuing through allies while hitting each ally only once.
Player collision still consumes those projectiles. Ordinary shots, telegraphs,
damage amounts and protected passages are unchanged. This must be retested;
the projected 45–48-second durations are estimates, not measured results.

A source audit found no recursive staff burst, split or chain mechanism behind
these totals: splits cannot split or proc, chain targets exclude the shared
lineage, splash excludes its direct target, and Staff Resonance excludes its
original target and uses a shared 0.2-second burst lock.
