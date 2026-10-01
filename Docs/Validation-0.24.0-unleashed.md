# Validation — 0.24.0 Unleashed

This pass implements the approved offensive-cadence, existing-upgrade and
Evolution-strength prompts. Source changes preserve saved identities, the
six-scroll acquisition rules, separate weapon progression, three-improvement
Evolution eligibility and Divine Spark payment. The nine Legendary-only parents
still have no Evolution branches.

## Executed gameplay checks

Development Editor build `Saved/Logs/Build-Unleashed-08.log` succeeded. The
combined relevant suite contains **65 distinct passing tests**: 60 passed in
`Unleashed02`, the remaining three passed their targeted `Unleashed03` rerun,
and `Unleashed04` passed four final checks (two repeated and two additional art
checks). Between runs 02 and 03 only test fixtures and the offscreen visual
recorder changed; gameplay source remained unchanged. Run 04 additionally
verifies the corrected pillar/spear presentation and persistent-effect opacity API.
Build 08 changes only four pillar presentation values after that run; its four
focused scene captures verify the final size, width and opacity.

- `Saved/Validation/PowerRetrofit/Unleashed02/Report/index.json`: 60 success,
  three failures subsequently corrected and rerun, none skipped.
- `Saved/Validation/PowerRetrofit/Unleashed03/Report/index.json`: all three success.
  The real Soul Harvest purchase fixture now earns Mastery II, power rank two
  and run level eight before buying Breadth. Lightning and Undertow assertions
  retain their hit, immunity and Echo contracts with the approved damage values.
- `Saved/Validation/PowerRetrofit/Unleashed04/Report/index.json`: all four success,
  including pooled frame, pause, rebase and cleanup checks. One test captured
  the editor's unrelated HTTP connectivity-probe timeout warning; no assertion
  failed. Runs 02 and 03 have no test-report warnings.
- Coverage includes all 38 parent powers and 76 numerical tracks, exact cadence
  previews and committed intervals, rarity-only promotion, ownership controls,
  24 actual Lunar Volley purchases before/after Evolution, distinct target
  seeking and moving-player return, summons and existing living Soul Harvest
  spirits, all 58 Evolution identities, scroll acquisition and whole-damage UI.
- Cadence stress delivers 100 Bird Swarm pulses per second at 15, 60 and 120 Hz
  within one endpoint pulse. Pause emits nothing. Individual spell clocks and
  the Evolution eligibility counter remain independent. Protected healing clocks
  are checked separately.
- The general Evolution runtime checks all 44 branches against a lone enemy,
  a moving boss and a crowd, plus Stormchain investment, effect-strength parity,
  finite secondary attacks, healing protection and a constrained-terrain
  Serpent Wake outward/breach/return sequence.
- The 384-shot regression retains the ordinary projectile allowance while
  confirming five earned Wild Hunt shots and two Divine Reprisal shots still
  spawn. Their projectiles do not consume that ordinary allowance.

Earlier runs and compilation failures remain preserved in Saved. Corrected
stale damage assertions did not weaken duplicate-hit, pause, Echo, healing or
terrain checks. Source review also fixed interrupted Static Field catch-up,
active summon windup timing, Soul Harvest lifetime text and the water return's
reachable origin. The compiler still reports the pre-existing unrelated
`RogueArtPreviewAudit.cpp` potentially-uninitialized `Top` warning.

## Controlled damage comparison

`Unleashed02/User/Saved/Validation/Ascension/ControlledBalance-20261001-012851.csv`
contains **348 cases**: 29 parents, base and both Evolutions, crowd and boss,
and low stationary / upgraded moving fixtures. The separate general-runtime
metrics are `Unleashed02/User/Saved/AscensionUnleashedMetrics.csv`.
Paths in this paragraph are relative to `Saved/Validation/PowerRetrofit`.

`Saved/Validation/UnleashedAnalysis02` matches the 174 low-investment cases to the
0.23.0 `Evolution03` evidence. Recorded upgrades, six-second duration and target
counts match. All 44 general branches exceed their current base where that base
has measurable output. Median Evolution/base output is 7.74 times against the
boss and 6.31 times against the crowd. Pillars delivers 36 genuine attacks;
Stormchain expands actual branching and concentrated lone-target strikes.
No matched healing value changed by more than 0.001.

These are controlled delivery comparisons, not whole-run DPS or victory-rate
predictions. Timed root recasts are suppressed in these six-second comparisons;
persistent and summon cycles continue. Old and new fixtures use different high
Life totals, neither depleted, so small health-difference results have floating
point rounding noise. The upgraded moving group is compared within its own
fixture, not directly to an older stationary run. Base Ion Sparks needs another
target; its evolved lone-boss output therefore has no finite base ratio.

## Visual and package evidence

`Saved/Validation/UnleashedFinalReview/Review.html` indexes **232 resolved clips**:
all 58 branches in each of four normal-camera scenes at 1920 x 1080. The source
reports are under `Saved/Validation/AscensionRuns/<label>User/Saved/Validation/Ascension/<label>`.

| Base capture label | Targets | Investment | Optional effects |
| --- | --- | --- | --- |
| UnleashedReview02-CrowdFull | 49 passive moving enemies | Low | Full |
| UnleashedReview02-BossFull | One passive moving boss | Invested | Full |
| UnleashedReview02-CrowdReduced | 49 passive moving enemies | Invested | 0.2 |
| UnleashedReview02-BossReduced | One passive moving boss | Invested | 0.2 |

Each clip simulates five seconds at 60 Hz and captures 21 frames at 4 FPS.
`UnleashedFix03-CrowdFull-FastForms` replaces Winter's Crown, Poseidon's Charge
and Living Lightning with 61-frame, 12 FPS captures to expose brief attack forms.
The crowd scenes use different investment and must not be read as matched speed
or size comparisons. The two boss scenes have matching investment.

Fix03 Columns/Spears reports replace Pillars of Judgment, Spear Tribunal and
Sentinels of Light after their art identity corrections. Fix04's four Pillars-only
reports supersede its first replacement: repeated pillars needed shorter,
narrower, more transparent bodies to avoid an oversized wall over the boss.
No texture sources or pixel grids changed. Per-clip manifests retain the actual
frame rate, effects, investment and source report; existing videos are reused
only when their source report is unchanged.

Both original boss reports recorded no Road of Phlegethon damage because the
hero's trail route did not cross the boss. The corrected Fix03 boss Columns/Spears
fixtures pass for both Cinder branches. Original failed reports remain intact;
the encoder accepts only a passing replacement with positive actual damage and
records each superseded failure. All nine Fix03 and four Fix04 reports pass.

Sampled visual review is recorded in `Saved/Validation/UnleashedSourceAudit/Visual-General.md`,
`Visual-Cadence.md` and `Visual-Companions.md`, with original-resolution spot checks
and per-branch observations. Reduced Riptide, Bronze Avenger and Ion forms can
be faint amid dense cyan enemies. The captures do not certify every intermediate
animation pose or readability over live hostile warnings.

Release packaging uses `Shipping-Unleashed-20260930-final/source-inputs.json`
under `Saved/Validation`, captured from clean committed source before cooking.
`Saved/Validation/Package-0.24.0-unleashed.json` is the separate packaging record;
it binds runtime files and ZIP checksum to that source revision. The release
ZIP includes `SOURCE-REVISION.json`. Build completion and package checks are
recorded by those generated reports rather than inferred from this source document.

## Limits

Automated isolated fixtures cannot establish full-run difficulty, actual
machine frame rates, human visual preference, or every possible
six-power interaction. The visual scenes keep enemies passive, so they do not
certify live hostile-warning readability. Unlimited Lunar Volley investment and
very fast multipart powers can increase simulation and rendering cost. No
finished packaged executable is launched automatically.
