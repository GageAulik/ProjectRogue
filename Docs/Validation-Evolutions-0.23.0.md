# Power Evolutions validation — 0.23.0

September 30, 2026. This report distinguishes automated delivery checks,
controlled numerical comparisons, visual review and packaging. None is a
substitute for a full human expedition.

## Scope

Two branches for each of 29 ordinary independent powers (58 total), three
committed improvements for eligibility, and one separately collected Divine
Spark on each map. The existing six Power Scroll opportunities, weapon
progression, saved identities and Legendary-only powers retain their roles.

See [progression rules](PowerEvolutions.md), [spell delivery formulas](PowerAscensionDeliveryLedger.md),
and [Moon Scythe / companion formulas](EvolutionCompanionLedger.md).

## Completed checks

- `Saved/Validation/PowerRetrofit/Evolution01/Report/index.json`: 57 native
  tests passed with no test warnings or failures. This included existing
  Divinity, Power Scroll, ordinary upgrade, Pan/ground-power, uncapped summon
  and whole-damage presentation checks, plus the new Evolution tests.
- `Evolution02`: four tests passed; one expected-damage assertion failed
  because it omitted the test enemy's 10% Magic resistance. Its expectation
  was corrected. The comparison and Spark/progression tests passed. This
  historical run is retained rather than overwritten.
- Production art import completed with zero errors. Five source atlases
  supply 18 reusable forms and 72 poses. All 365 final measured sampling
  checks passed, including the occupied-body sampling correction for padded
  hound and shade canvases. Source/sampling inspection is separate from
  actual-game review.
- `Evolution03`: the updated 44-branch delivery/compatibility test, 174-case
  comparison, Spark and progression tests passed. The Moon integration test
  exposed a test-observation mistake: the orbit can hit during leftover time
  in the outbound-to-orbit transition, before the next frame starts. Its
  assertion now measures accumulated damage before Return Flight. No gameplay
  was changed in response to that assertion.

- `Saved/Validation/PowerRetrofit/Evolution04/Report/index.json`: final focused
  run passed all five tests, with zero warnings or failures, in 12.52 seconds
  of test execution. This includes progression/payment, Spark placement and
  lifetime, all transformed attacks, Moon/companion source isolation, ordinary
  upgrade compatibility, representative effects-strength parity and all 174
  numerical comparisons. The linked CSV is copied from this final run.
- `EvolutionVisual01`: all 58 branches completed 61 actual-game frames each
  at 12 FPS. All 283 harness checks passed, including actual enemy damage for
  every branch, normal camera width, 12 UI screenshots and protected player
  files remaining unchanged.
- `EvolutionVisual03`: all 91 checks passed. This refreshes ten affected
  branches (Ion Sparks, Shades of Styx, Alpha Pack, Moon Scythe and Pestilent
  Bloom) and all 12 UI images after targeted delivery, sampling and marker
  fixes. The Spark's yellow-outlined vessel is visible at both tested
  resolutions, and the 1600-pixel terrain capture is present. The earlier
  `EvolutionVisual02` is retained as failed diagnostic evidence: its filter
  stopped at the first comma and its UI wait exposed missing shader preparation.
  Neither issue affected combat state. The final filter retains commas and
  the Spark uses the established background Canvas-material preparation path.

The consolidated review is `Saved/Validation/EvolutionFinalReview/Review.html`:
58 five-second gameplay videos and 12 UI images. `Manifest.json` identifies
the original run for every clip and the final UI source. Individual full
screenshots remain in the corresponding `AscensionRuns` folders. Read the
[art review](EvolutionArtReview-0.23.0.md) and [UI review](EvolutionUIReview-0.23.0.md)
for exactly what was inspected and the remaining human-review limits.

The editor build succeeds; its only reported C++ warning is the
pre-existing possibly uninitialized `Top` in `RogueArtPreviewAudit.cpp`, outside
this change.

## Windows package

### Initial local package

This first package did not record a project source commit. It is retained as
local validation evidence and must not be published as a source-associated
GitHub Release. Its checks below concern runtime archive integrity only.

- Shipping build/cook/stage/archive succeeded: `Saved/Logs/EvolutionShippingBuild.log`.
  The cook reports zero errors and zero warnings.
- Release: `Releases/ChroniclesOfStyx-0.23.0-evolutions-Windows-x64.zip`.
  ZIP size: 502,794,023 bytes; expanded runtime: 653,515,226 bytes.
- `Saved/Validation/Package-Evolutions-0.23.0.json` records 35 runtime files,
  their SHA-256 values, successful ZIP CRC verification and no private or
  development files. Four development metadata files were excluded. Runtime
  prerequisites, licenses, launchers, friend instructions and patch notes are
  included.
- ZIP SHA-256: `a25b57595ec01cdd72e62b68be2c8a5d92ea5431cf56b1a21aa2ba2064ddbbc1`.
- The root launcher prefers this release and retains earlier fallbacks.
  The finished Shipping executable was not launched, as requested. Runtime
  checks and screenshots above use the isolated editor build.

### Source-associated publication

The publication rebuild uses the package suffix
`ChroniclesOfStyx-0.23.0-evolutions-r2-Windows-x64` to preserve the initial local
archive. `Scripts/build_evolutions_shipping.ps1` requires committed inputs,
records every tracked file's hash, builds Shipping from clean build products,
and checks those inputs again afterward. The package embeds
`SOURCE-REVISION.json` and binds its archive checksums to that recorded commit.

Completion evidence belongs in
`Saved/Validation/Shipping-Evolutions-0.23.0-r2b/build-record.json` and
`Saved/Validation/Package-Evolutions-0.23.0-r2.json`. Publication is conditional
on those records reporting success; the earlier package checks above do not
substitute for the new build record. This packaging pass does not add gameplay
changes or repeat the full gameplay audit suite, and the completed executable
remains closed.

The first source-associated attempt (`Shipping-Evolutions-0.23.0-r2`)
compiled, cooked and archived successfully, but failed the after-build source
check because Unreal's Android File Server editor module generated a token in
DefaultEngine.ini. That archive is not publishable. The Windows project now
disables that unused plugin; `r2b` records the fresh retry from its own commit.

## Controlled numerical method

[Raw comparison results](EvolutionBalance-0.23.0.csv) contain 174 cases:
29 parents × unevolved / first branch / second branch × a 24-enemy crowd
or one Stygian Warden. Every case runs six seconds at 60 simulation steps per
second with matching parent rank, rarity, attached upgrades and target geometry.
The CSV records the exact learned upgrades per case.

The fixture runs the production attacks, projectiles, summon actions, typed
damage, statuses and triggers. It measures actual enemy Life loss, affected
targets, healing, displacement, attack counts and projectile population.
The initial timed cast is then held on cooldown; already running persistent
effects and summon attacks continue. Hit-, crit-, retaliation-, kill- and
volley-triggered powers receive their appropriate trigger. Soul Harvest begins
with 12 souls. Lunar Volley and learned Return Flight are present in all Moon
Scythe comparisons; their damage tradeoffs are retained.

Enemy movement and contact damage are disabled, positions are restored after
each step, and the Warden retains its resistances. Therefore a crowd ratio
includes changes in coverage and delivery, not just a damage multiplier.
Ion Sparks has no legal next target against an isolated enemy and correctly
records zero there; that case is not a boss-damage benchmark. CPU timings are
fixture execution measurements, not frame-rate or maximum-crowd benchmarks.

## Findings from the controlled comparison

- Sacred Ground's two branches each deliver 1.50× the crowd damage in this
  fixture. All three variants heal exactly 0.1 Life; extra visible figures and
  pillars do not multiply the healing. Pillars of Judgment reaches only 0.38×
  the single stationary boss damage because its spread strikes miss that
  position. That positional tradeoff is a priority for human balance review.
- Stone Ward reaches 1.40× / 1.70× crowd damage and 1.72× / 1.21× boss damage.
  Roots retain their contact behavior and earned stone count.
- Moon Scythe now captures nearby lane targets for its committed new phase.
  The branches reach 1.40× / 1.60× boss damage and 1.04× / 0.98× damage across
  the fixed crowd. Shorter captured paths trade far-side coverage for the
  orbit/descent; neither branch increases healing.
- Ion Sparks reaches 8 / 6 affected targets in the crowd, excluding its
  original departure enemy. The two branches deal 5.55× / 8.40× the baseline
  crowd damage through additional links and phases. Its isolated-boss result
  remains zero because it requires another enemy.
- Pestilent Bloom's traveling / rooted forms reach 1.75× / 1.54× crowd damage
  and 1.12× / 1.08× boss damage. Rooted flowers retain their live footprint
  between half-second damage ticks without receiving another tick.
- Wide-area forms such as Rain of the Ossuary produce much larger crowd
  ratios than boss ratios. Review target coverage and damage together before
  treating a high crowd ratio as a scalar damage increase.

The final representative effects-strength comparison covers both branches of
Thunderbolt, Thornlash, Pestilent Bloom and Stone Ward at 0, 0.2 and 1. Their
delivered damage and hit counts are identical across those settings. This
checks gameplay independence, not visual readability at every effects setting.

## Limits for human playtesting

- These checks do not establish win rate, every rarity/gear/talent combination,
  or performance at the largest attainable summon/projectile population.
- Dense fixed-target recordings can obscure individual silhouettes. They
  demonstrate real animation and delivery but cannot guarantee readability
  in every overlapping enemy cast or reduced-effects setting.
- There is no persisted active-run checkpoint in this project. Live state is
  verified across menus, streaming and rebasing; permanent saves are retained.
- Legendary-only parents are intentionally deferred, and each chapter currently
  has one Spark reward record. A future chapter allowance above one requires
  extending the record collection, not just changing the configured number.
