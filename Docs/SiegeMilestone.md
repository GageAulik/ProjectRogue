# Combat balance and Final Surge — 0.18.0

September 17, 2026. This pass keeps the 900-second descent, approved artwork,
camera, character identities, save IDs, six collectible Power Scroll rewards,
separate weapon progression and unlimited passive slots.

## Shared movement

Ordinary walking uses `ARogueHero::MovementPacingMultiplier = .675`, previously
`.90`. Fresh Hoplite/Hecate walk at 283.5 units/s, Atalanta at 310.5, and Keiana
at 297. All sustained/temporary movement limits from 0.17.1 remain. Dodge, Swift
Step, wolf lunge and blink distances/speeds are unchanged, as are the one-charge
capacity, 6s base recharge and 3.5s minimum.

The balance bot and chronicle movement audit use effective walking speed. Scroll
destinations remain fixed: the old 30–60s straight-line travel envelope becomes
40–80s because walking takes one third longer. This is an intentional consequence
of the requested pacing change; route, bridge and streaming checks remain.

## Weapons and permanent routes

Additional melee attacks are subordinate echoes, separate from ranged projectile
count. The former 0.25s primary interval floor has been superseded by a 0.001s
technical safeguard, so attack speed has no practical gameplay cap. Echoes
are staggered when their delay fits within the existing cycle; otherwise
their reduced hits accompany the primary release. They never delay the next
primary attack or reduce sustained damage. The first hit retains its early-game
profile; extra members use reduced damage, shared chain budgets and bounded
on-hit opportunities.

Current weapon damage upgrades use 30% per rank multiplied by rarity; their
weapon-specific speed upgrades retain their own coefficients. Permanent attack
speed takes the first 20 percentage points at full value and half of subsequent
points with no positive cap. Silver Volley grants one additional
member, or two at Legendary. Attack-speed drawbacks apply after the positive
pool: Heavy Draw's -15 points remain a real cost even with excessive positive
gear bonuses. Ordinary secondary damage is 40%; Silver
Volley starts at 40% plus 1.5 percentage points per weighted rank,
bounded at 50%. Pierce retains 75% damage per hit. Extra members cap at two
melee echoes or five ranged shots, keeping the reduced attacks useful without
restoring unbounded multiplication.

Stable talent IDs now represent more bleeding, control, defensive counters,
finishers, independent-power bonuses and summon synergies. Existing character
and talent ownership remains intact. See the talent descriptions for triggers
and tradeoffs; gear/talent stat descriptions still share one formatter.

Of 33 positive Strength, attack-speed and count stacking nodes, 13 replace raw
stacking with conditional or power mechanics and two convert count to reduced
melee echoes. The raw replacements are 39% of that audited set.

The deterministic weapon-only envelope keeps every fresh cycle and base damage
unchanged. Its exaggerated late stack illustrates the removed multiplication;
it is not a prediction of normal-run DPS or a comparison of whole builds.

| Character | Fresh direct DPS, before / after | Late envelope DPS, before / after |
| --- | ---: | ---: |
| Hoplite | 27.78 / 27.78 | 2,609.44 / 221.44 |
| Keiana | 29.21 / 29.21 | 2,744.15 / 232.88 |
| Atalanta | 32.26 / 32.26 | 3,030.32 / 275.56 |
| Hecate | 25.51 / 25.51 | 2,396.34 / 293.74 |

This comparison excludes critical hits, target count, conditional talents and
on-hit powers. It uses the old unrestricted formula for the before column and
the actual current combat stats for the after column.

## Power development

Mastery specializations unlock at parent rank 2 and run level 8, with existing
mastery prerequisites. Once three powers are owned, level-up category weights
are 10 weapon / 30 passive / 60 owned-power development. Eligible candidates,
locks, rerolls, banishes and fallback rules still enforce ownership.

Autonomous-power Common Potency gives +50% damage and a bounded range drawback;
Breadth gives +30% area, a 10% shorter cooldown and -5% damage. Promotions have
explicit caps. Weapon-triggered powers retain their separate prior scaling.
Weak repeated effects, utility damage benefits and summon evolutions are
documented individually in [Power upgrade coverage](PowerUpgradeCoverage.md).
Source-specific marks cannot amplify unrelated weapon damage.

## Final Surge and Warden

14:00–15:00 requests eight enemies every 0.20s, with no recovery beat or final
20-second lull. The 180-enemy cap, dangerous chapter-five roster, formations,
reserved champions/trials/scroll encounters and serialized hostile warnings
remain. Ordinary enemy health is unchanged.

Warden base health is 27,000, previously 54,000. With normal deadline scaling
this is approximately 193,154 instead of 386,308 health. Its three phases must
each release a complete first pattern. Excess burst stops at the next threshold
until that phase's pattern finishes; there is no long timed invulnerability.
Odyn's Lightning Bolt also respects these phase boundaries. It can wound an
early-phase Warden but cannot skip its unperformed patterns; an intact shield
still absorbs a lightning strike before health is exposed.

Arrival retires the live crowd and hostile projectiles without kill rewards.
Already-earned XP and coins attract, and earned gear is secured through its
ledger. Hearts, consumables and uncollected Power Scrolls remain deliberate
pickups. Health and dodge resources carry over; arrival never fully heals.

## Combat text

Shield absorption never creates a combat-number event. Bleed/status ticks of
any magnitude and ordinary direct hits below 5 damage share one 0.35s display
window per recipient. The window does not extend when new ticks arrive.
Large direct hits, critical hits and healing remain separate. All health loss
and source attribution happen immediately; only the label is combined.
The existing caps remain: 96 combat labels, 384 projectiles and 160 VFX sprites.

The first sustained crowd capture passed the frame-time budget but still showed
too much floating text. A separate presentation budget now draws at most 32
normal labels and 48 labels total when more than 60 living enemies are visible,
returning to the sparse display at 50 or fewer to avoid threshold flicker.
Healing and critical hits take priority, then nearby recipients; stable event
identities and retention reduce flicker. Sparse combat is unchanged. The
underlying 96-event buffer, exact amounts and damage attribution remain intact.

## Validation method

`ProjectRogue.Balance.SiegeEarlyMiddleLateAllCharacters` records 12 deterministic
character/tier cases (seed 170218, 50ms steps). Thirty-second wave segments use
actual chapter spawn rates, enemy health/AI, weapon/power collisions, damage
reporting and real build health on a clear reference floor. Permanent points are
spent through the normal legality checks; equipment is seeded valid Rare gear.
Owned powers and upgrades are declared diagnostic build snapshots, not a claim
that every random run produces those offers.

Separate boss probes use the same build and a larger hero health pool to measure
damage output without bot death censoring every result. Boss incoming damage is
reported separately. These probes are not normal-run victories or win rates.
Early/middle builds that cannot kill within 180s report a censored result.

`Scripts/run_siege_render.ps1` launches the packaged opt-in stress scene with an
isolated transient profile: 180 ordinary-health enemies, live AI and Final Surge
director, six rank-3 powers, real terrain/camera and a larger hero health pool.
It measures actual on-screen enemies and nearby threats, safety caps, frame
times and screenshots. Steady samples exclude startup and one second following
screenshot requests; all-frame percentiles remain in the report. The p95 frame
budget is 33.333ms. This fixture measures maximum-density rendering, not survival.

Recorded verification and package evidence follow the balance observations below.

## Native02 balance observations

The corrected 12-case matrix passed in `Mastery-SiegeNative02`. Evidence:
`Saved/Validation/Mastery/SiegeNative02User/Saved/Validation/Siege/BalanceMatrix.json`.
Native01's matrix is superseded: it assigned some ranks above their catalog caps
and an unavailable Legendary power, so its damage results are not balance evidence.

Early/middle/late snapshots use run levels 5/18/35 and 1/4/6 acquired powers.
Every power and upgrade is Common; the snapshots have no mastery specializations
and are legal, deliberately unoptimized builds. The early/middle cases spend
1/11 level choices; late Hoplite/Atalanta/Hecate/Keiana spend 30/34/34/33 of the
34 available choices. Actual ranks and costs are included in the evidence file.
All acquisitions, parent requirements, six-slot limits and rank caps are checked.

Wave columns cover only the 30-second segments, beginning at run times
30/420/840 seconds. DPS is actual health damage divided by segment duration,
summed across all targets; it is not single-target DPS. `W/P/S/O` means weapon,
independent power, summon and other attributed effects. Weapon share includes
all four categories. Visible counts approximate the reference camera view.
Life lost is cumulative incoming wave damage after mitigation. A censored boss
result means the Warden was still alive when the separate 180-second probe ended.

| Character | Snapshot | DPS W / P / S / O | Weapon share | Visible mean / peak | Life lost | Wave survived | Warden |
| --- | --- | ---: | ---: | ---: | ---: | :---: | ---: |
| Hoplite | Early | 28.2 / 21.1 / 0 / 0 | 57.2% | 9.3 / 16 | 0 | Yes | >180s, censored |
| Hoplite | Middle | 62.6 / 226.7 / 0 / 0 | 21.6% | 8.2 / 25 | 0 | Yes | >180s, censored |
| Hoplite | Late | 1,185.5 / 7,447.3 / 0 / 0 | 13.7% | 99.6 / 166 | 64.9 | Yes | 170.55s |
| Atalanta | Early | 20.9 / 22.4 / 0 / 0 | 48.3% | 7.7 / 15 | 0 | Yes | >180s, censored |
| Atalanta | Middle | 65.5 / 223.8 / 0 / 0 | 22.6% | 9.1 / 20 | 20.4 | Yes | >180s, censored |
| Atalanta | Late | 571.8 / 5,086.9 / 0 / 0 | 10.1% | 120.1 / 171 | 186.5 | Yes | >180s, censored |
| Hecate | Early | 19.8 / 0 / 19.3 / 7.5 | 42.5% | 8.5 / 15 | 0 | Yes | >180s, censored |
| Hecate | Middle | 107.7 / 93.9 / 70.5 / 17.2 | 37.2% | 6.5 / 19 | 0 | Yes | >180s, censored |
| Hecate | Late | 1,701.1 / 6,075.6 / 844.8 / 120.8 | 19.5% | 112.4 / 159 | 36.7 | Yes | >180s, censored |
| Keiana | Early | 42.0 / 12.4 / 0 / 0 | 77.2% | 7.7 / 13 | 0 | Yes | >180s, censored |
| Keiana | Middle | 108.9 / 180.3 / 0 / 0 | 37.7% | 5.3 / 17 | 0 | Yes | >180s, censored |
| Keiana | Late | 7,187.7 / 1,540.5 / 352.2 / 0 | 79.2% | 62.2 / 107 | 36.8 | Yes | >180s, censored |

The 90–150s Warden target is **not met by these snapshots**. Late Hoplite needs
170.55s; at 180s Atalanta, Hecate and Keiana have removed approximately
84.9%, 81.1% and 79.4% of the Warden's health respectively. Their boss probes
spend approximately 94–100% of sampled frames in basic-attack range and 4.3–4.4%
dodging, so the difference cannot be attributed solely to long travel downtime.
Range presence is not a guarantee of a landed attack, especially for moving
projectiles and position-dependent powers. Common rarity, absent Potency/Breadth
and unoptimized power combinations also limit these specific builds.

Large crowd DPS coexists with modest boss damage: area hits count every enemy,
while the boss probe has one target. Late Hoplite and Atalanta are strongly
power-led in these waves; Keiana remains 79.2% weapon-led, above the requested
50–65% weapon-focused target. These are warnings about build-dependent output,
not proof that all characters meet the desired damage shares. Follow-up balance
work should compare source breakdowns in focused, mixed and specialized builds
before changing global damage or Warden health again.

All twelve short wave segments survive. This does not establish the requested
new-player death rate, late-game survival rate or full-run victory rarity. These
fixtures omit scroll travel, the complete encounter schedule and accumulated
attrition; the boss probes increase hero health and consequently suppress
low-health behavior. Validate those campaign outcomes with full legal runs and
player playtests. The packaged stress evidence separately measures actual
terrain, camera projection and sustained crowd performance.

## Completed verification and playable release

September 17, 2026, Windows x64, Unreal Engine 5.8:

- `SiegeNative02` ran all 191 native tests: 190 passed, no warnings; the remaining
  weapon test exposed invalid equipment in its new test setup. The setup was
  replaced with a separate transient profile, legal Magic equipment and actual
  talent purchases. Its focused `SiegeNative03` rerun passed with no warnings.
  All 191 tests therefore have passing evidence; there is no unresolved failure.
- Coverage includes every character's movement and weapon cadence, hitch-safe
  echoes, shared chain/proc budgets, Silver Volley, retained Heavy Draw drawbacks,
  earlier specializations, source-specific marks, draft weights, Final Surge
  boundaries/caps/reservations, Warden phases/arrival, actual bleed and shield
  feedback, crowded-label selection, scroll travel/rebasing and progression.
- Five copied profiles from versions 6, 8, 9, 10 and 11 passed compatibility checks.
  Source saves, inventories, identities and reload results remained unchanged.
- Packaged `SiegeShippingScroll01`: **68/68** checks. Two initial map scrolls and
  four scheduled rewards still produce six distinct powers; acquisition and
  ordinary level-up choices remain separate.
- Packaged `SiegeShippingUI01`: **91/91** checks at 135% reading scale, with 14
  screenshots. This covers menu return navigation, power choices/tooltips,
  two simultaneous Moon Scythes and their moving-player return.
- Packaged `SiegeShipping01`: **12/12** stress checks. Both rendered captures
  were inspected. Enemy shapes, orange attack lanes, player position and HUD
  remain visible; nearby labels replace the previous dense blanket of numbers.
- Shipping build succeeded. Packaging verified all ZIP entries and hashes,
  included 34 runtime files, and excluded save files and development metadata.
  The older playtest closed normally; the 0.18.0 release was launched at
  1600×900 and its game process/window was verified responding.

The packaging compiler exposed two existing audit helpers named `Json` in one
unity compilation unit. Renaming the environment audit's local helper resolved
the collision without changing game behavior.

### Packaged performance

Hardware: Intel Core i9-10850K, NVIDIA GeForce RTX 3090, 64GB RAM. Windowed
1920×1080 Shipping build, default renderer, 25 seconds of live Final Surge
gameplay; no compilation or native test run overlapped this measurement.
The previous 0.17.1 playtest process was still open during the audit.

| Measure | Recorded value |
| --- | ---: |
| Steady rendered samples | 2,276 |
| Mean frame time | 8.36ms |
| p95 / p99 frame time | 9.60 / 10.37ms |
| Living enemies, mean / peak | 178.12 / 180 |
| Visible enemies, mean / peak | 102.98 / 175 |
| Visible threats within 650 units, mean / peak | 90.54 / 158 |
| Steady frames with at least 160 enemies | 100% |
| Peak crowded normal / total drawn labels | 32 / 38 |
| Peak stored labels / projectiles / VFX | 96 / 8 / 59 |
| Peak concurrent warning actors | 3 |

Steady measurements omit the first four seconds and one second after each
screenshot request. All-frame p95 was 9.61ms; the maximum all-frame interval was
221.62ms, so the cold-start/capture-inclusive run was not hitch-free. This is a
high-end-PC measurement, not a minimum-spec guarantee. The stress hero has an
expanded health pool solely to keep the scene running; it does not demonstrate
ordinary-player survival.

Evidence is under `Saved/Validation/Mastery/SiegeNative02`,
`Saved/Validation/Mastery/SiegeNative03`,
`Saved/Validation/Siege/SiegeShipping01User/Saved/Validation/Siege/SiegeShipping01`,
and the matching `SiegeShippingScroll01` / `SiegeShippingUI01` report folders.

Release: `Releases/ChroniclesOfStyx-0.18.0-siege-Windows-x64/Play.bat`.
Shareable archive: `Releases/ChroniclesOfStyx-0.18.0-siege-Windows-x64.zip`
(462,161,569 bytes). Package manifest: `Saved/Validation/Siege/Siege-Package.json`.
SHA-256: `d934eb2bf1926fc2c9057692888561c04159f52da798deb914cbfef1152ad118`.
