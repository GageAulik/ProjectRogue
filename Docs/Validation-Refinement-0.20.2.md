# 0.20.2 refinement verification

Date: September 25, 2026. Evidence root: `Saved/Validation/Refinement202`.

## Scope and balance

The shared starting basic-attack multiplier changes from 0.80 to 0.56: exactly
70% of the previous value. Power and summon base damage are unaffected.
Measured Cuts grants 10% per Common rank and Honed Edge 20%; their existing
rarity multipliers remain. Internal damage precision is retained while shared
display helpers round damage and percentages to whole numbers.

Moonlit Renewal preserves `Sword.MoonDance`, its sword mastery prerequisite
and two-rank limit. Each rank grants 0.1–0.5 Life per second by rarity. The
Spring's regeneration choice grants 1 Life per second for that run. Both retain
fractional healing; neither restores Life immediately on selection.

Shield Skeleton base shield changes from 110 to 165. The native test applies
real weapon, Power and summon hits to actual shields, including blocking,
break stagger and release of the broken formation slot. At difficulty zero:

| Encounter time and explicit fixture | Old shield with new damage | New shield |
| --- | ---: | ---: |
| 180s, level-1 spear, 11.2 damage | 20 hits | 29 hits |
| 180s, Common Ember Fan rank 1, 32 damage | 7 | 11 |
| 180s, Legion rank 1 at run level 6, 15.24 damage | 15 | 22 |
| 540s, level-8 spear and two Common damage ranks, 30.464 damage | 12 | 18 |
| 540s, Common Ember Fan rank 3, 60 damage | 6 | 9 |
| 540s, Legion rank 3 at run level 20, 30.4 damage | 12 | 18 |

The spear comparisons isolate the shield increase after the additional weapon
nerf. They are reproducible fixtures, not claims about every player's loadout.

## Verification record

- Editor build `Editor02.log` passed. An existing ring-placement test needed
  its direct encounter-enum header include rather than relying on another
  translation unit's includes.
- `Native01/index.json` initially passed 29 of 30 focused checks. The failed
  Moonlit Renewal fixture attempted to restart during an active run, which
  correctly does nothing. It now uses end run, return to preparation and
  embark, asserting a new run identity and cleared upgrade ownership.
- `Ground01` captured 34 frames of real anchored Bloom and Fault Line casts;
  all 84 automated assertions passed. Selected live frames were visually
  inspected for frond motion, spores and molten flow. Pause, pooling and
  cleanup also have focused native coverage.
- `Pickups01` exposed a fixture that set Playing before calling StartRun,
  preventing the normal scroll/Spring setup. Its repaired version requires
  a live run, six opportunities and a genuine Spring interaction.
- `Fissure01` passed its timing and damage assertions, but image review found
  its first warning invisible. Additional material-readiness and actual
  shader-parameter checks were added before accepting the rendered result.
- The user's audio correction supersedes shortened or coalesced pickup cues:
  preserve the original sounds and start pickups immediately, with no custom
  concurrency limit or deferred playback. No old event may replay after pause,
  mute or device recovery.

- Final editor compilation passed (`Editor03.log`). `Native02/index.json`
  passed all eight affected audio/healing tests. `NativeFinal.json`
  consolidates **30/30 passing current tests**, with no warnings, and records
  the two audio tests replaced after the user's correction.
- `Fissure02` passed **66 assertions** at 1600×900 with combat effects disabled.
  Preparing the newly imported shader before the frozen capture resolved the
  missing first warning. Image review confirmed orange warning fill, the
  actual pulse flash, cracked active lanes and the intact safe gap.
- `Pickups02` passed **52 assertions** at 1600×900. Image review confirmed all
  five equipment rarity beams and the outlined Spring before and after the
  synthetic engine origin shift. Collection removes the beams and the Spring
  reward removes its marker. The third image's backdrop is invalid: this
  fixture shifts the Arena actor through `SetNewWorldOrigin`, then instantly
  rebuilds streamed chunks under the shifted actor. Normal gameplay uses
  `ARogueArena::RebaseIfNeeded`, which excludes that actor. Thus capture 03
  supports removal/claim state only, not terrain rendering. No production
  terrain change was made for this unrelated fixture limitation.

## Shipping package

Windows x64 Shipping compilation, cook, stage and archive succeeded
(`Shipping.log`). All **389 captured source/config/material inputs** still
match their pre-build hashes (`BuildInputsVerification.json`).

The actual archived executable passed three offscreen checks:

- `ShippingGround01`: 84 assertions and 34 animation captures at 1920×1080.
- `ShippingPickups01`: 52 assertions at 1920×1080, with the same documented
  synthetic-origin backdrop limitation in capture 03.
- `ShippingFissure01`: 47 assertions at 1600×900, with combat effects off.

Selected packaged spell, marker/beam and warning captures were inspected.
The release executable matches the audited archive by SHA-256. The release
ZIP contains 34 runtime files, includes prerequisites and notices, passes CRC
verification and contains no saved profiles or development files (`Package.json`).

Artifact: `Releases/ChroniclesOfStyx-0.20.2-refinement-Windows-x64.zip`
(466,359,612 bytes).

SHA-256: `6ca9eade08f48736e93a7adbb59c2af757e78af55e9edf0629cb0d77b2a9c1fb`

Earlier failed reports are retained rather than overwritten. All checks use
detached or isolated profiles, and visual capture runs offscreen. This is
targeted verification, not a full human run or a subjective audio listening
session. No normal game window was opened.
