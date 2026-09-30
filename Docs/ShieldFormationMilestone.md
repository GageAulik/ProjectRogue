# Shield collision and continuous formations

Living Shield Skeletons with intact large shields block the player's movement. The rule applies to walking, dodges and blink, including the swept path during a slow frame. Damage immunity still prevents damage; it does not permit passing through a shield. Every other enemy, and a Shield Skeleton whose shield is broken or whose owner is dead, retains pass-through movement.

Collision uses each shield owner's existing ground body radius and the player's 24-unit radius. There is no invisible ring collider. Oblique movement slides along the shield, and an existing overlap can move outward. Moving shields stop before entering the player instead of pushing the player into terrain. Shield melee reaches two units beyond the combined collision radii so its warned attack still reaches a player touching the new collision boundary.

The ring reserves enough members to close every gap from its off-screen arrival
perimeter at the current camera width and aspect ratio. Every requested slot
must be placed; terrain or population pressure defers the whole ring. A failed
actor spawn rolls back that attempt without death rewards. Two authored
opportunities at 3:00 and 9:00 retain their identity across encounter delays;
missed opportunities coalesce instead of stacking catch-up waves.

As of 0.19.3, production uses two concentric circular ranks, with a shared
sequence of validated approach frames. The rectangular outline from 0.19.2
was rejected and is superseded. Small local terrain adjustments must preserve
the circular silhouette; sites that cannot fit both complete ranks defer.
Members retain their original slot identities and fixed world anchor. Planned
terrain-blocked sectors can hold while other sectors advance only as far as
physical shield spacing permits. Terrain can halt further contraction before
the rings enter a stationary camera view; both ranks remain reachable by normal
collision-safe player movement. Both ranks move atomically; unexpected
obstructions, attack warnings and slows preserve the enclosure. Flat-ground
production also uses two ranks. Power push and pull cannot move an intact ring member
out of its slot; damage, status effects and shield breaking still work normally.
A broken member immediately releases its collision and retreats, leaving a
usable opening which surviving members do not refill. The other rank remains
intact, so escaping the whole enclosure requires openings through both ranks.

An intact ring does not expire into a free escape. After a real breach, once the player is beyond the ring radius plus 1.5 view widths and the entire surviving group is off-screen, those same actors leave formation and resume ordinary pursuit. This cleanup neither replaces actors nor awards kills or loot. Run-end and boss-arrival cleanup remain unchanged. World rebasing translates the fixed anchor and slot targets without resetting the formation.

Native coverage is in `ProjectRogue.Encounters.ShieldCollisionWalkingDodgeBlinkAndSealedRings` and the updated `AnchoredRingsWallsSpiralsAndPersistentGaps` test. These exercise all enemy-kind collision exceptions, real hero movement at normal/low/hitch frame rates, movement into a stationary hero, slide/overlap escape, the initial perimeter, terrain obstruction, long-lived enclosures, immediate broken-slot access and safe off-screen cleanup. Compilation and execution results are recorded by the coordinating validation pass; adding a test is not a passing result.

Playtest constraint: a complete off-screen ring requires an unobstructed set of ground positions. Production terrain should be checked for successful placements as well as correct deferral; flat-fixture enclosure tests alone do not establish how frequently suitable placements occur in a live run.

Earlier Host validation: `HostNative04` passed all 25 encounter checks, including shield
collision and formation coverage. The real-terrain fixture placed all 71 ring
members after eight reachable-site attempts; the cooked visual audit also passed.
See [Host verification](HostMilestone.md) for reports, captures and their limits.

The 0.19.2 terrain and scheduling changes passed all 28 encounter checks,
successful approach across three production seeds and twelve supported-view
cases, and actual player traversal through a broken shield in the packaged
game at two resolutions. See [0.19.2 verification](Tides-0.19.2.md).

The circular two-rank implementation and its current validation evidence are
documented in [0.19.3 verification](Rings-0.19.3.md).
