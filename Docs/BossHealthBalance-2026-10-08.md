# Chapter II and III boss health calibration

Talos now has approximately **4 million Life** at his normal 20-minute arrival,
and Aeacus approximately **4 million** at his normal 30-minute arrival. Their
fixed authored base values are 302,238 and 96,271. The final production test
observed 4,000,004 and 4,000,016 Life respectively, before optional difficulty
bonuses. This is 9.159 times Talos's former health (+815.9%) and 4.011 times
Aeacus's (+301.1%).

Only these two catalog entries change. Chapter I, ordinary enemies, champions,
boss attacks, rewards, timings, resistance, phase requirements and the fractional
Evolution contract retain their existing behavior. Health never depends on the
player's damage or loadout. Existing elapsed-time, chapter and difficulty factors
still apply once.

## Math and selection

At scheduled arrival, the existing effective/base factors are approximately
13.234615 for Talos and 41.549538 for Aeacus. The authored values therefore use
`desired effective Life / existing arrival factor`, rather than multiplying a
four-million catalog entry again at spawn. Maximum Unyielding Foes retains its
existing double-health effect.

The earlier individual-power audit justified testing 8M/12M, but did not measure
whole current builds. The new complete-build matrix uses current weapon pacing,
six powers, real purchases, one Evolution in Chapter II and two in Chapter III.
It measures boss-only Life lost separately from surrounding enemies, opening
burst, sustained damage, incoming damage, completed phase patterns and survival.

Four matched ordinary/optimized pairs per boss use identical character level,
run level, generated Rare level-6 equipment, talent manifests, available choices
and controlled offer rarity. Talos's run level is 120 and Aeacus's 151; each
fixture can spend at most Level minus one paid choices, with six scroll
acquisitions separate. Actual receipts and unused choices are recorded. These
are selected veteran fixtures, not measured average players or offer frequencies.

Matched ordinary sustained DPS after the opening five seconds has medians of
approximately 40,591 for Talos and 45,098 for Aeacus. Multiplying those by 75 and
105 seconds gives initial budgets of 3.04M and 4.74M, followed by real encounter
checks rather than assuming continuous damage. Talos's exposure, execute bonuses,
movement, phase floors and actual attacks make raw DPS division insufficient.

The 8M/12M check was too long for several ordinary builds while optimized builds
still finished at the phase minimum. A 3M/4M check kept all ordinary builds
successful but had fight medians around 57/73 seconds. Testing 4M/5M brought
Talos's median to 73 seconds; at 5M Aeacus, Atalanta died at 108.65 seconds after
removing 4.25M Life. The final 4M/4M settings retain that viable bow build.

## Before and after controlled fights

Seed 933271, current combat in both arms. "Before" changes only health back to
the former catalog value in the current module; it is not an older-binary or
human-playtest comparison. Final-target figures are actual attacks-enabled
encounters, including phase requirements and a deterministic move/dodge driver.

| Character | Talos before | Talos at 4M | Aeacus before | Aeacus at 4M |
|---|---:|---:|---:|---:|
| Hoplite | 21.10s | 64.80s | 18.97s | 64.58s |
| Hecate | 21.10s | 28.77s | 18.97s | 25.62s |
| Atalanta | 21.10s | 116.42s | 25.62s | 95.83s |
| Keiana | 21.10s | 82.17s | 25.62s | 81.78s |

The second-seed production run (933272) observed the real final catalog health.
All 20 finite-build fights succeeded, including ordinary, optimized, summon and
weapon-proc fixtures. Ordinary Talos durations were 28.77–83.18 seconds; ordinary
Aeacus durations 25.62–74.67 seconds. Different generated gear and combat outcomes
matter; neither run estimates player win rates.

## Remaining damage spread

With matched tier inputs, optimized families deal approximately 21–24 times the
ordinary sample's sustained Talos damage and 24–30 times its Aeacus damage.
Keeping ordinary fights under 90/120 seconds while requiring optimized fights
to take at least 30/45 seconds would require spreads no larger than 3/2.667.
There is no fixed health value that meets both conditions in this sample.

This pass prioritizes ordinary-build viability. Strong optimized families still
finish around the existing 21/19-second phase minimum. Raising health enough to
contain them would create much longer ordinary fights. Their ability damage
needs a separate balancing decision; no unrequested damage nerf or adaptive boss
health is hidden in this pass. Maximum-investment stress fixtures remain separate
from finite-budget tuning.

## Damage precision and regressions

At million-Life values, the existing float subtraction could discard small
fractional hits. Talos and Aeacus now retain a double rounding remainder while
keeping the float UI/property API. Initialization and external pool changes
resynchronize it. Existing 66%, 33% and one-Life phase floors still discard
blocked damage immediately; it is never banked for later release. Other enemy
pool arithmetic and shield behavior are unchanged.

Exact Life loss reaches the existing run-report and telemetry formats through
double Life arguments. Existing named-item post-hit checks also compare precise
Life, so real tiny hits qualify and shield-only or blocked contacts do not.

`ProjectRogue.BossHealth.AuthoredArrivalScalingAndFractionalDamage` verifies
arrival scaling, maximum health difficulty, fixed health independent of player
damage, tiny hits, exact attribution, healing/assignment resets, UI fractions,
phase-floor conservation, item gates and JSON precision. Seventeen existing
reporting, telemetry, named-item and boss-mechanic tests passed. The first new
test fixture doubled MaxHealth while leaving the boss below its protected phase
floor; after completing the fixture's final phase, that precision test passed.
The final catalog also passed the health and both boss lifecycle regressions.

The first sustained stress pool exhausted and allowed execute-threshold
contamination. Those reports remain preserved and are superseded. The completed
84-case matched matrix uses a 5B/10B measurement pool and rejects any sustained
window crossing 35% Life. All windows completed without crossing that threshold.

## Evidence and limits

- `Saved/Validation/BossBalance-20261008/Review.html`: final summary, exports and
  links to complete reports.
- `Saved/Validation/BossBalance/BossMatched01`: 84 completed matched cases,
  sustained and attacks-enabled comparisons, zero technical failures.
- `BossTuning01`: 20 attacks-enabled 3M/4M checks; `BossTuning02`: eight 4M/5M
  ordinary checks. A gameplay defeat is an outcome, not a test harness failure.
- `BossProduction01`: 20 final production-health fights with seed 933272.
- `Native01`, `NativeRepair01` and `NativeFinal01` under the task evidence root
  preserve original failures and focused passing repairs.

Fights use a clear native arena, selected offers and deterministic aiming and
dodging. Boss adds and projectiles are real; chapter terrain, ambient waves,
human errors and a full expedition are not simulated. Sustained windows separately
suppress hostile attacks and phase floors, and omit exposed-core and low-Life
execute bonuses. Deaths and time limits never become invented kill times.
All 19 protected saves and three preference files were preserved in the final
runner. An independent task snapshot also preserved the 19 saves across earlier
runs whose original runner had a zero-file snapshot bug.

The final editor module is compiled and verified. No new playable package or
release was created.
