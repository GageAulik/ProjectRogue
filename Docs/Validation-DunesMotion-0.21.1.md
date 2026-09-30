# Combat presentation and close melee — 0.21.1-motion

## Scope

This pass replaces the desert enemies' single-pose transforms with authored
animation frames, connects attack-specific warnings to existing combat clocks,
and gives all 25 enemy kinds visible close-range attacks on both expeditions.
Existing attack damage, special timings, encounter scheduling and progression
are retained. Added proximity attacks are a deliberate gameplay change.

Ordinary close strikes prepare for 0.5 seconds, recover for 0.45 seconds and
have a 1.4-second cooldown after release. Elites and bosses prepare for 0.65
seconds, recover for 0.6 seconds and have a 1.8-second cooldown. Each applies
its existing contact damage once. Shield skeletons keep their existing
0.5-second preparation, 0.75-second recovery and 1.4-second cadence; Closing
Ring members retain their animation-only warning without ground decals.
Existing warned lunges and charges retain contact damage. Idle overlap and
ordinary movement do not cause an unannounced hit.

Melee commits its origin and facing, checks the target's current position and
terrain at release, respects dodge immunity, and cannot replace committed
specials or their recovery. After a close attack, an overdue boss special gets
its opportunity. A nearer summon can be the committed target.

## Artwork

- `ArtSource/AshenDunes/Animation/`: ten unchanged source sheets, 168 poses,
  complete prompts and measured frame metadata.
- `ArtSource/AshenDunes/ContactMelee/`: Spirit palm strike, Archer bow shove and
  Oracle staff jab, four poses each. Their normal Shores sprites resume outside
  the close attack, including death.
- Generated runtime metadata validates source hashes for all 13 sheets and
  180 source poses. Each sheet uses a fixed canvas and scale, measured pivots,
  per-frame facing and alpha bounds. Not every authored alternative is used;
  for example, the Guardian walks with poses 0 and 3 so an overhead hammer
  anticipation pose cannot read as ordinary walking.
- Imported material sampling limits longest canvas dimensions to 48 pixels for
  ordinary enemies, 64 for champions and 80 for Talos. Nearest filtering, no
  mipmaps, true alpha, frame isolation and existing lighting receivers remain.
- Dunes shield skeletons use the animated Hoplite body and their separate shield.
- Dunes warnings and new close-melee warnings render above ground and below
  actor/scenery artwork. Existing Shores special-warning presentation is retained.
- Projectile warnings describe continuous swept collision envelopes and end at
  cover. Ring warnings preserve the actual rectangular chord union and safe
  gaps. Ground impacts flash on the damage event; projectile warnings clear
  when fired. Falling columns use aspect-correct pieces inside each full lane.

## Completed native checks

`Saved/Validation/DunesMotion/Native02/index.json`: **12 tests passed, zero
failures, warnings or skipped tests**.

The suite covers all 25 kinds committing and releasing a single melee strike;
harmless anticipation and recovery; cancellation; dodge, range and flanking
avoidance; pause; rebasing; terrain obstruction; summon-facing commitment;
Shores replacement-sheet visibility and restoration; shield-ring behavior;
flying-enemy contact rules; Warden safety; existing warning lifecycle and
geometry; authored animation lifecycle; Dunes projectile and ground patterns;
and boss special/recovery scheduling.

The first run passed 11 of 12 tests. The column test fixture had retained
sanctuary scenery, which correctly blocked two intended test lanes. Removing
that scenery from the isolated geometry fixture fixed the test; runtime cover
and damage geometry were not weakened. A later test-only pointer iteration
compile error was fixed before the successful final editor build (`Editor06.log`).

## Rendered review and package

`Saved/Validation/DunesMotion/Motion1600v2User/Saved/Validation/DunesVisual/Motion1600-v2/`
contains **21 motion sequences, 1,106 original 1600×900 frames and 223 passing
checks, zero failures**, plus `MotionReport.json` and a local `MotionReview.html`
sequence player. The review includes all ten desert enemies/champions/boss,
alternate champion attacks, every Talos pattern, crowded overlap with optional
effects disabled, and the three Shores replacement melee clips plus a desert
shield guard. Normal camera width remains 1,500. Captures show clear actor
silhouettes and ground-level warnings beneath bodies. Talos columns remain
within the three actual lanes and Furnace Rings retain their safe openings.

The first exploratory sequence fixture placed subjects behind a treasury chest.
The final fixture moves them to clear ground in the same real court, so attack
poses can be judged. Earlier captures are preserved, not used as final evidence.

The full 1920×1080 static audit recorded 281 passing checks and two fixture
failures: after opening the Oracle offering, it attempted to change maps without
closing the interaction. `EndRun` and `ReturnToPreparation` correctly rejected
that phase, as did map selection/start. Earlier normal unlock/selection/start
checks passed. This is a known limitation of the optional combined static
fixture; no gameplay phase guards were relaxed. The separate production
combat-only invocation (`Combat1920User/.../Combat1920/Report.json`) passed all
**189 checks with zero failures**, covering the remaining 1080p combat scenes.

`Editor06.log` and `Shipping.log` confirm successful final editor and Shipping
builds. Shipping retains an existing unrelated C4701 warning in
`RogueArtPreviewAudit.cpp` concerning `Top`; there were no build errors.
`BuildInputVerification.json` verifies all 445 captured source/config/Dunes
asset hashes remained unchanged during cooking. All `/Game/Art` is explicitly
included in packaging; the new warning and animation materials are present in
both cooked shader-library metadata files.

`Saved/Validation/DunesMotion/Package.json` records the clean friend archive:
34 runtime files, four excluded development metadata files, required runtime
dependencies/notices present, no private or development files, ZIP CRC verified.
The new release preserves the previous version:

- `Releases/ChroniclesOfStyx-0.21.1-motion-Windows-x64.zip`
- 492,933,773 bytes compressed; 643,364,412 bytes expanded.
- SHA-256: `2a3da2929305ca14b901ba71e141667c05ad2abd83f4bfcbdddd9110ccd3c0c1`.

The project launcher now prefers 0.21.1 and retains earlier release fallbacks.

## Limits

The motion fixture advances production enemies, warning actors and projectiles
at 30 Hz and captures original game-rendered frames at 10 fps. It holds hero
attacks and encounter spawning, chooses initial special patterns, and triggers
death to inspect complete sequences. Contact clips use actual proximity
admission. The overlap scene deliberately stresses readability rather than
normal attack admission. Actor tick timings from this fixture are not a GPU or
full-game performance benchmark. This pass does not establish full-run balance
or replace a human playtest. The final packaged game is not launched.
