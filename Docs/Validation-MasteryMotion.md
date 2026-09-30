# Mastery delivery retrofit — September 30, 2026

Implementation ledger for the mastery/weapon portion of the approved ability
retrofit. These are concrete runtime choices, not a claim of completed visual
acceptance or balanced late-run performance. Root integration owns compilation,
native execution and rendered validation; this subtask did not run a build.

## Numerical components

`Q` is the existing parent rarity factor. `r` is the parent rank. The shared
base-damage helper adds purchased signed flat upgrades after the anchored
component. Existing hero/source scaling and purchased percentage damage then
apply once. Critical averages and status DPS are not part of these anchors.

| Power | Common anchor and normalized rank curve | Delivery and preserved budgets |
| --- | --- | --- |
| Moon Scythe | 100 × `(22 + 17r) / 39` × Q | Per eligible blade hit. Existing Twin Moons still makes two simultaneous 70% blades; Return Flight remains 50% per blade and follows the moving player. Flat authored saw rotation and per-pass records are untouched. |
| Ember Fan | 100 × `(18 + 14r) / 32` × Q | One eligible hit per enemy across the entire advancing front. Visual frames and width do not multiply damage. Baseline speed 520, reach 260 and full angle 80 degrees. Retains the 3.8-second cast clock and separate Burn `(2 + 2rQ)` DPS for 3 seconds before source modifiers. |
| Frozen Spikes | 100 × `(22 + 18r) / 40` × Q | Three circular eruptions share one target-hit record. Baseline lane reach `320 + 20rQ`; eruption radius 70 before area scaling. Release times 0.45, 0.61 and 0.77 seconds. Spike artwork count is not a damage multiplier. |
| Searing Brand | 200 × `(12 + 14r) / 26` × Q, before ready heat | A surviving target of a critical basic hit receives one released strike. The separate existing two-second recovery and Potency/Breadth recovery tradeoffs remain. Once ready, heat fills over 4 seconds and caps at +50% direct damage. Burn remains `(3 + 2rQ)` DPS for 3 seconds; Lingering Brand makes it 5. |
| Pestilent Bloom | Retained `(5 + 4rQ)` per pulse | No verified source raw damage was substituted. A 0.35-second seed flight precedes four seconds of living time. Eight baseline pulses remain 0.5 seconds apart, beginning at rooting. Decay remains `(2 + 2rQ)` DPS for 3 seconds. |
| Cinder Trail, Fault Line, Granite Ring | Retained existing raw formulas | Existing overlap cadence, once-per-pass targets, return pass and source attribution remain. New duration/propagation modifiers change their actual runtime clocks. |

Raw anchor sources: [Ring Blades](https://hot.fandom.com/wiki/Ring_Blades),
[Dragon's Breath](https://hot.fandom.com/wiki/Dragon%27s_Breath),
[Frost Avalanche](https://hot.fandom.com/wiki/Frost_Avalanche),
[Flame Strike](https://hot.fandom.com/wiki/Flame_Strike).
[Undergrowth](https://hot.fandom.com/wiki/Undergrowth) has no verified raw
damage/tick table in this research; Bloom is an explicit retained exception.

## Delivery, existing upgrades and ordinary choices

Bloom prefers the densest reachable cluster among the nearest twelve candidate
enemy positions within 480 distance. Its seed follows a captured clear path;
the planted bloom stays anchored. Radius grows from 20% to full over one second,
then shrinks during the final 0.6 seconds. Collision, the visible outline,
Wither and death-triggered Contagion use the living footprint. Contagion retains
its three-target, 100-distance and one-second shared limits. No extra seeds,
spores that deal damage, health farming or regeneration scaling were added.

Frozen Spikes captures its direction and terrain-limited lane at release.
Warnings occupy each actual eruption circle. Brittle retains the current
runtime's **25%** conditional bonus; older documentation saying 40% is stale.
Second Eruption repeats each cluster's captured original hits after 0.4 seconds.
It cannot acquire new enemies, reapply Frost or create another Echo.

Ember Fan is a 45-unit-thick traveling front with widening coverage and the
existing six-frame fire artwork. A target is hit once even when it overlaps
several visual frames. Flashover keeps its 35% bonus against an already burning
target. Backdraft repeats captured hits after 0.35 seconds per root impact.
Captured Echo amounts include the original conditional/source bonuses and
the hero's Echo multiplier; later status/stat changes do not recalculate them.

Searing Brand captures its original target and destination. Its animated fire
strike travels for distance/720 seconds, bounded to 0.12–0.65 seconds. Terrain
stops it; dead/deleted targets cancel it; a target that leaves the captured
impact footprint evades it. It never transfers to a replacement enemy. The old
instant brand hit is removed. Kindled Burst eligibility is captured from Burn
at release and produces its existing 90-radius, 35%-of-strike burst at impact;
the burst cannot Echo or trigger another brand. Heat does not multiply Burn.

Ordinary runtime hooks added in this scope:

- Moon Scythe: Full Moon applies shared damage/area modifiers; Momentum changes flight speed.
- Ember Fan: Relentless Wave uses the shared signed flat damage and cadence modifiers; Momentum changes front speed. At Common parent rank one, rank-two Legendary Relentless Wave leaves 16 direct damage before source modifiers; no clamp hides its drawback.
- Frozen Spikes: Strength uses shared damage; reach extends the captured lane.
- Pestilent Bloom: Strength uses shared damage; Early Blossom reduces actual growth time, leaving pulse cadence and lifetime intact.
- Searing Brand: Strength uses shared damage; Gathering Heat shortens ready-heat accumulation without raising the cap.
- Cinder Trail: Strength uses shared damage; duration extends actual patch lifetime without changing the shared overlap clock.
- Fault Line / Granite Ring: Strength uses shared damage; Momentum shortens propagation duration, retaining per-pass accounting.

The new stat amounts and rarity rules are defined centrally in
`RoguePowerUpgrades.cpp`; no competing rarity table was added here. Existing
`PowerEvolution.*` identities remain ordinary owned-power choices. New major
Evolutions remain deferred.

## Verification status

Added `ProjectRogue.Divinity.MasteryCapturedMotionAndBankedFire`. It exercises
parent rank/rarity normalization, ordinary upgrade first/maximum ranks,
positive signed wave tradeoffs, delayed and captured fan/ice delivery, Bloom
target selection and growing coverage, bounded ready heat, critical gating,
Burn/Kindled Burst/Lingering Brand, lost targets, terrain, pause, rebasing and
run cleanup. Existing ground compatibility tests were updated for actual
travel timing and numerical anchors, retaining their conditional damage,
captured Echo, resistance, status, duplicate-registry and Contagion assertions.
The Moon Scythe flight suite retains its moving-player return, simultaneous
Twin Moons and terrain checks with the new raw anchor.

Editor build05 succeeded. The new mastery test and the existing Moon Scythe
flight suite passed in both Native01 and Native02. The corrected ground
compatibility fixture passed in Native02. [Integrated validation](Validation-PowerRetrofit.md)
records rendered evidence and release checks; [balance snapshots](Balance-PowerRetrofit.md)
record the measured damage and CPU timings with their limits.

## Native01 assertion corrections

The first integrated native pass exposed two stale delivery assumptions in the
older tests. Static Field now waits for its first timed storm-core pulse, which
deals the adopted 20-damage baseline; its coverage test still checks all 390
unique enemies and a duplicate registry entry. The captured ground-Echo test
now waits for the Ember front and all three ice eruptions to finish before
introducing an enemy that must be excluded from the later Echo. The earlier
failure was an eligible later root hit while the front was still traveling.

Other corrected assertions predated this retrofit: Silver Volley enables one
basic-attack Echo for every weapon and adds `0.02 × rank × quality` Echo damage;
the saved extra-projectile affix enables basic-attack and Power Echo with five
added Echo percentage points; Soul Harvest earns a soul after six kills; and
the compact talent catalog already uses its reduced authored bonuses. Tests
now check those existing contracts, including repeated refresh/acquisition
idempotence, without changing production behavior. All corrected fixtures
passed in Native02; its only warning was an unrelated engine connectivity
probe timeout, with zero failed assertions.
