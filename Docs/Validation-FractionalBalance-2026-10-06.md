# Fractional Ascensions — validation record

Status: implementation compiled; regression reruns, paired damage comparisons
and offscreen priest checks completed. No new playable ZIP was packaged.

## Baseline

The reference is the completed 0.25.2-passage Build05 editor module, SHA256
`697DDA45F237731A83DE7253C3E3CBF05F7C705A34BC850799EBF7E477C21E48`.
All 485 source inputs were copied before this pass and matched the recorded
Build05 source manifest. Evidence is under
`Saved/Validation/FractionalAscensions-20261006/Baseline`.
Baseline runners can record in-progress working-file hashes after agents begin
editing; their loaded binary and the preserved baseline source are authoritative.

## Policy

Each transformed damage event receives 0.10 of its corresponding fully scaled
unevolved parent component, once. This replaces former Ascension amplification,
cast allocations, chain attenuation and per-victim storm decay. Ordinary named
effects keep their own component ratios. Sacred Ground's parent pulse already
shares damage among nearby victims; its per-victim parent reference is captured
at commitment, without later allocation across transformed pieces.

Retained ordinary Cinder Trail damage and Titan's ordinary orbiting stones are
unchanged; their added attacks are fractional. Mountain's transformed contacts
are fractional. Moon Hunt's two ordinary bites remain ordinary; its third rush
is fractional. See `Fractional-AscensionCoverage.md` for all 58 branches.

## Completed damage comparisons

- Paired maximum Potency: all parents, base and both branches, single target,
  moving boss, mortal250 and durable250; 3-second warmup, 15 measured seconds.
- Paired maximum Breadth: all parents, base and both branches, moving boss and
  durable250; same windows.
- Paired early and mid investment: all parents, base and both branches, small8
  mortal packs and moving bosses; 2-second warmup, 10 measured seconds.
- Runtime fractional-component, source inheritance, status and Echo checks;
  weapon cadence, priest pursuit/impact, and actual objective route checks.
- Offscreen priest captures at normal camera dimensions.

`Saved/Validation/FractionalAscensions-20261006/Review.html` contains the
filterable results and priest gallery. `Comparison.json` preserves all 894
matched comparisons: 870 main comparisons plus 24 combined weapon comparisons.
Every selected after-case passed. All 29 parents and 58 branches are present,
including base controls. The comparison tool verifies configured windows,
purchase histories, gear/talents, source identity, damage/critical inputs,
enemy health, geometry and compiled-module identity before writing a report.

One original baseline case, Cinder Trail / Ashen Pursuers / Potency / mortal250,
reached the 120-second wall-time limit after 13.7167 measured simulation seconds.
`FractionalBaselineCinderRetry01` completed the requested 15-second window with
the same original module and inputs, allowing a longer wall-time limit. Its
successful result replaces only that explicitly failed row in the comparison;
the original timeout remains preserved. No truncated measurement is compared.

| Ascension comparison | Nonzero baseline cases | Median measured DPS change |
|---|---:|---:|
| Maximum Potency, durable 250-enemy crowd | 58 | -91.5% |
| Maximum Potency, mortal 250-enemy crowd | 58 | -62.7% |
| Maximum Potency, moving boss | 57 | -92.2% |
| Maximum Breadth, durable 250-enemy crowd | 58 | -91.7% |
| Early investment, small 8-enemy group | 57 | -83.4% |
| Early investment, moving boss | 55 | -92.3% |
| Mid investment, small 8-enemy group | 57 | -68.8% |
| Mid investment, moving boss | 57 | -92.0% |

These are medians of per-branch ratios, not a pooled damage total or a promise
about win rates. All main arms retain original weapon pacing to isolate the
Ascension changes. The combined arm uses the same new module and verifies the
Hoplite's 4/3 weapon interval, including inherited volley-power intervals.

### Known balance exceptions

The uniform 10% event rule is **not a universal nerf**. At maximum Potency in
the durable250 fixture, Storm Sovereign rises from 2,960,150 to 5,239,127
aggregate DPS (+77.0%), and Thunderhead from 2,903,952 to 5,502,275 (+89.5%).
Their numerous independent chain contacts no longer share the old cast damage
limit. The requested fraction and existing attack patterns are retained;
these branches need a separate repeat/chain-count decision if they must also
lose crowd damage. The values are summed across the entire crowd, not damage
to one enemy.

In that same fixture, Pillars of Judgment falls from 333,866 to 85,741 DPS
(-74.3%); Hydra Vines from 18,661 to 1,601 (-91.4%); Labyrinth of Thorns from
31,154 to 2,114 (-93.2%). Thirty comparisons have zero baseline damage and
therefore no defined percentage change. Eleven comparisons carry floating-point
damage quantization warnings. The two evolved Thornlash durable results have
approximately 1.8–2.1% absolute quantization differences; consult recorded
resolved damage when assessing small differences.

## Regression and visual validation

- Editor Build02 compiled the gameplay used by every after-damage arm and both
  priest capture runs. Module SHA256:
  `B8092F9837B26EC0BA6FDC49C01E08645953B0B5B53B4246794EA09E2A4EBDBB`.
- `FractionalNative01` ran all 322 project tests: 314 passed cleanly, 3 passed
  with engine connectivity warnings, and 5 failed because their expectations
  or fixtures still assumed the prior behavior.
- Corrected the blank-court sample that now contains the relocated shrine,
  the old fixed melee interval, the pillar resistance calculation, an extreme
  storm target that died before all expected hits, and the pre-landing Moon
  Scythe sample. Exact fractional damage, emission counts and Echo assertions
  remain; no gameplay was changed to satisfy these tests.
- Build03 compiled those four corrected test files. The production source
  remains identical to Build02. `FractionalFinalChecks01` passed all 11 tests,
  including all five previous failures and the principal changed behaviors.
  Final module SHA256:
  `4317B8F09D11F79F9332E24A4B7059EE28C87F8E6D6F42469A4B7EDC6FEC4C73`.
- Full-suite warnings were three engine HTTP connectivity-check timeouts;
  their associated gameplay assertions passed. The final 11-test run has no
  warnings or failures. The full suite was not needlessly repeated after the
  test-only corrections; the preserved reports show both runs explicitly.
- `FractionalIdol1600` and `FractionalIdol1920` each passed 79 checks over five
  production scenes. Inspected the captures at 1600×900 and 1920×1080, including
  walking frames, early/late warning and impact. The circle uses a clean outline
  and growing cast fill, and damage occurs only on release.
- Actual production routes pass for all fourteen fixed objectives. The shortest
  all-objective route is approximately 347,876 units. Both opposite chalices
  require at least nine minutes even under the deliberately generous movement
  bound in `Fractional-Objectives-Weapons.md`. Combat can add substantial time.

Build logs, input hashes, the baseline association, comparison manifest and
test-only source delta are retained under
`Saved/Validation/FractionalAscensions-20261006`. Native and screenshot reports
are under `Saved/Validation/MourningCauseway/Runs` using the labels above.

The existing fixtures suppress enemy attacks; moving-boss phase gates are
precompleted to measure damage. Results cannot establish survival difficulty or
real fight duration. Dense-crowd sums are aggregate damage, not per-enemy DPS.
No human play session was launched. The final editor module is compiled; this
pass does not create or publish a packaged Windows build.
