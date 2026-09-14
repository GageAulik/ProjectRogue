# Combat feedback and coordinated waves

This pass adds pixel combat feedback, physical obol coins and coordinated enemies.
Existing stable kinds 0–12 are preserved; Shield Skeleton is 13 and Whirl Bat is 14.

## Combat feedback

Normal health damage is white and contains only digits, critical health damage is
red with a burst, and actual healing is green with a heart. All use bitmap glyphs
and a dark stroke. Shield absorption is silent: it still removes the exact amount
from shield durability and updates shield wear or break presentation, but creates
no combat number and remains excluded from health-damage reports. Health-damage
and healing events retain exact deltas even when their displayed number is rounded.
Tiny normal health-damage ticks from the same target combine within 0.12 seconds;
crits and heals remain separate. The buffer is bounded at 96 events. Menus pause
event age, and world recentering shifts event anchors. Options contains three
independent default-on switches.

## Coins

Run-time kill, XP, elapsed-time, boss, shrine, chest and trial obols become gold coin
records. The balance increases only when a valid nearby pickup claims its record.
The ledger coalesces nearby stationary awards, preserves distant streamed records,
and bounds active presentation actors. Magnets gather coins as well as XP. Victory
waits for physical collection rather than directly adding outstanding currency.
Coins use the existing short loot sound through Master and Sound Effects volume.

## Enemy patterns

- Shield Skeletons have a separate shield pool. Every damage source reaches that
  pool first; the breaking hit never spills into health. Cracks show two damage
  stages, then the shield disappears and the skeleton staggers out of formation.
  Shield loss produces no floating damage number; those wear and break states are
  its feedback until later hits reach health.
- Closing rings spawn entirely outside the current viewport, including their full
  animated sprites, shields and overhead health bars. Their initial radius encloses
  the expanded projected viewport corners at the current zoom and aspect ratio.
  The normal view retains 48 angular slots; other ordinary zooms use 38–60, with
  the entire wave reserved in the enemy budget. The broad arrival slowly closes
  toward a dense circular wall with a spacious interior and a minimum 68-unit
  target spacing (about radius 520 with 48 members). Ground steps also reject
  overlapping ring bodies while members take terrain detours. Radial approach is normally
  12 units per second, scaling up to 36 for exceptionally large arrival distances.
  The ring holds its safe radius for 35 seconds, then withdraws over 10 seconds.
  The center captures the player's world position when the encounter spawns and
  remains fixed there. Player movement, dodging, camera movement and escaping the
  enclosure never translate or rotate the ring; world-origin rebasing translates
  its stored coordinates while preserving that same location in the world.
  Angular slots never renumber or refill: breaking a shield makes its skeleton
  stumble diagonally outward, opening a route while the remaining wall contracts.
- Bronze Companies are separate advancing walls with rear archers and flank routes.
  Shield skeletons warn before a short melee strike and recover afterward; stepping
  away before its release avoids the hit.
- Hostile skeletal archers become eligible at 90 actual run seconds, independent
  of seed, difficulty or normalized chapter timing. Earlier company support slots,
  commander reinforcements and cursed-altar ambushes use melee skeletons instead.
  Allied skeletal archers remain available through their normal summon powers.
- Hounds tighten their orbit, warn before a committed lunge, then recover. Individual
  offsets and the shared warning scheduler stagger their attacks.
- Whirl Bats arrive in three staggered arms and pursue the player's current
  position along counterclockwise curves. Each bat turns its own flight heading
  toward an inward-and-tangential approach, straightening near contact. Running
  and turning change their pursuit goal without carrying their bodies; teleports
  never translate the swarm or increase its movement speed. A bat that reaches actual
  player contact attacks with the normal contact cooldown, then peels outward so
  later arrivals have room. Departing bats remain killable and only despawn once
  offscreen; uncontacted waves begin departure after 70 seconds. Ambient Whirl Bats
  also use this curved pursuit. Harpies retain their ordinary contact pursuit.
  Flying enemies damage only at physical player contact; no remote projectile,
  pulse or orbit-distance attack is emitted. Kills use normal drop rules.

Formation planning checks terrain and occupied slots. Blocked slots stay open;
living formations retain their slot identities while taking local steps around blockers.
Ground pursuit and formation steering use bridge waypoints when water blocks the
direct path; water collision is independent of whether nearby terrain is streamed.
Flying movement ignores specified low ground clutter and still respects tall
architecture. The encounter director introduces patterns over the run and reserves
room for a wave instead of evicting living enemies.

## Artwork and verification

Original sources, full prompts and prepared atlas hashes: `ArtSource/CombatWaves`.
Preparation: `Scripts/prepare_combat_waves_art.py`; import:
`Scripts/import_combat_waves_art.py`. Textures are under `/Game/Art/CombatWaves`,
animation profiles under `/Game/Art/Animations`. Generation used built-in image_gen.
Python cleanup and packing use the user's existing authorization and preserve originals.

Native tests and opt-in rendered audits cover combat deltas, settings, shield damage,
coin accounting/streaming, contact-only flight and coordinated movement. Validation
results and screenshots are saved under `Saved/Validation/CombatWaves`.

Historical validation before the offscreen/pursuit/orbit refinement on September 13,
2026: editor build 05 succeeded; Native03 passed
all 114 gameplay tests; Formation02 passed 67 checks; Final03 passed 56 combat
display and settings checks at 135% text size. Screenshots were inspected for
the dense ring, shield wear and removal, visible coins, flying enemies and
number-only white damage. Player saves and preferences matched their pre-test
hashes. Representative captures and the report paths are in
`Saved/Validation/CombatWaves/Final`.

After the September 13 offscreen-ring and inward-orbit refinement,
Build-Crossings-07 succeeded and NativeFinal05 passed 119/119 tests. The rendered
FormationNormal02 audit passed 76/76 checks, including full sprite/shield/bar
offscreen arrival, closing-ring gaps, and bats orbiting a moving player. Native
checks also exercise continuous movement at 378 units/second with turns,
teleports, rebasing, tall obstacles and contact-only damage. Final evidence is
indexed in `Saved/Validation/Crossings/Final/Validation.json`. One rendered
formation capture retains an unresolved black band at a neighboring ground chunk
boundary; this is recorded for separate rendering diagnostics.

The subsequent fixed-center correction removes skeleton rings from the
player-following update used by bats. Build-FixedRing-02 succeeded; NativeFixedRing01
passed all 13 encounter tests and FormationFixedRing01 passed all 77 rendered
checks. The native ring fixture starts at a nonzero position, moves the player
inside and outside the enclosure, changes camera position/zoom, and rebases the
world while checking all surviving anchors and slot angles. Bat running/turning,
contact-only flight, shield, melee, pursuit and other encounter checks still pass.
The rendered escape capture shows the ring left around its original location.
Final evidence is in `Saved/Validation/Crossings/FixedRingFinal/Validation.json`.

The later curved-pursuit and archer-delay pass is verified in
`Validation-CurvedFlightSharedGear.md`: final native checks pass 125/125 and the
formation review passes 78/78. Whirl Bats now steer toward the moving player
without inheriting player displacement; hostile archers unlock at 90 seconds.
