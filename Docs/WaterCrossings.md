# Water crossings and encounter refinement

The September 13 follow-up makes visible rivers impassable to ground movement.
The seeded river column, side, width and regular stone bridge positions are shared
between environment drawing and logical collision. Tests and queries do not rely
on whether a chunk's decorative meshes have finished loading.

Walking, dodges and lunges stop at the shoreline. Blink can still pass a narrow
prop but cannot skip water between two dry endpoints. Radius margins keep bodies
on the bank and inside bridge edges. Ground actors steer toward a bridge approach
and exit; companions use their bounded local route search along those waypoints.
Ground regrouping cannot teleport across an intervening river. Flying creatures
and spectral ghosts retain their aerial movement.

Asterion caches a bounded local route around props when approaching a crossing.
His charge remains committed to its warning and stops at terrain. Summoned archers
can acquire, wind up and shoot across water when their projectile path is clear;
their own bodies still require a ground crossing.

Existing raised stone site platforms are dry land and retain their established
positions and IDs. Their visible footprints are removed from the water collision,
so shrines and trials stay reachable. Ordinary decorative clearing overlays sit
below the water, while the bridges and raised site stone stay above it.

The related HUD pass uses a compact taller timer, a collected-run-Obol counter
under the map, and matching shrine/god emblem frames. All Crossroads offerings are
free of Obol costs; health sacrifices, other drawbacks and one-choice exhaustion
still apply. Permanent purchases are unaffected.

Skeleton rings begin outside the actual view and slowly contract around the
player's position captured at spawn. Their center stays fixed when the player moves
or escapes; only world-origin rebasing translates its stored coordinates.
Whirl Bats orbit the player and steadily tighten their radius before contact;
they cannot attack at orbit distance. See `CombatWaves.md` for the encounter details.

Validation on September 13, 2026: editor Build-Crossings-07 succeeded and
NativeFinal05 passed all 119 tests. Rendered water checks passed 23/23; HUD checks
passed 53/53 at normal reading size and 53/53 at 135%; the formation audit passed
76/76. Checks cover all four characters, bank/dodge/blink blocking, bridge passage,
Asterion routing, companion movement and cross-water archer fire, dry coin drops,
free offerings, the currency counter and icon frames. Old encounter test fixtures
now use guaranteed dry spawn positions rather than seed-dependent water cells.

Player profiles and preferences matched their pre-test hashes. Reports and
representative screenshots are indexed in `Saved/Validation/Crossings/Final`.
One formation screenshot has an unresolved black band at a neighboring ground
chunk boundary. Behavior checks passed, but its base-ground rendering needs
follow-up diagnostics; the visual pass is not an assertion that all terrain
rendering is free of defects.
