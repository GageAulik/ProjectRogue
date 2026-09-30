# 0.19.4 — Ring delivery and independent schedules

September 24, 2026. This revision addresses playtesters missing Closing Rings
in 0.19.3 and makes scheduled events independent of one another.

## What failed before

The prior director could wait indefinitely for living elites, earlier
champions or another enclosure. Its ring placement checks also accepted
formations that halted outside a stationary player's view. Earlier validation
moved to favorable terrain and walked toward those formations, so passing it
did not establish ordinary gameplay delivery. The historical 0.19.3 report now
records that limitation.

## Independent clocks

| Event | Default run time |
| --- | --- |
| Bronze Company Power Scroll champion | 1:30 |
| First two-rank Closing Ring | 3:00 |
| Asterion, second Power Scroll champion | 5:00 |
| Lost Procession Power Scroll champion | 7:30 |
| Second two-rank Closing Ring | 9:00 |
| Hound Pursuit Power Scroll champion | 10:30 |
| Stygian Warden | 15:00 |

These times scale with diagnostic run duration. Each event owns its pending
identity and placement retry clock. Ordinary timed formations likewise retain
their original due time and formation type. Earlier actors do not need to
arrive, die or drop rewards before a later event can run. Pause and choices
still freeze the run clock. A failed safe placement retries only its own event.
Actual victory still ends the run through the existing reward-collection flow.

Scheduled capacity is separate from ambient reinforcements: up to 360 ring
members across both enclosures, 32 major-encounter actors, and the finite
ordinary formation timetable's authored maximum. This prevents ambient crowds
or surviving earlier scheduled waves from taking later events' reserved space.
No event creates kill rewards by replacing or deleting another encounter.

If a committed champion actor disappears without being defeated, only its
leader is replaced. Its existing escorts survive and its original scroll
identity remains bound to the event; retries cannot accumulate escort groups
and spend the capacity reserved for later champions. The Warden and Asterion
first try their existing preferred arrival area, then search the remaining
visible ground when surviving formations occupy that area. All separation and
terrain checks still apply.
Ordinary and designated formations also try bounded farther positions around
the player if their preferred entry lanes intersect a standing ring. This
prevents a sealed ring from occupying every candidate distance for the Hound
Pursuit champion while leaving earlier shield members and reward IDs intact.

## Visible, safe circles

Polar placement finds complete nested circular ranks around scenery. It checks
ground, water, loaded terrain, body separation, closed shield gaps and the
shared movement path. An offscreen approach is accepted only if both ranks
can become visible to a stationary player. The alternative is a closer complete
formation with a three-second amber warning; arriving skeletons cannot block
or attack until the warning ends. Existing pixel art and the gameplay camera
are reused.

Geography still matters. A narrow bridge or river bank may not have room for a
complete ground-based enclosure. The event stays pending until a safe site
fits; it cannot erase props, fill deep water or spawn a partial circle. Broken
shields remain earned openings. Shared paths and actor identities survive
rebasing, and run cleanup resets both opportunities and all retry state.

## Verification

Verified September 24, 2026 against the final code and Shipping archive:

- `Shipping03.log`: Windows x64 Shipping build, cook, stage and archive succeeded.
- `NativeFinal03/index.json`: **220 passed, 0 warnings, 0 failures, 0 unrun**.
- `NativeFinal03-CopiedProfiles.json`: all five copied profiles (save versions
  6, 8, 9, 10 and 11) passed exact retained-data, backup and reload checks;
  their input files remained unchanged.
- `Final1600` and `Final1920`: the packaged executable passed **40 checks at
  each resolution**, with no failures and seven saved captures each. These
  cover Undertow's outward push, a complete warned arrival, both active ranks
  visible at normal zoom without moving the hero, and walking through an
  opening earned by breaking one shield in each rank. Runs used offscreen
  rendering and disposable profiles; no normal game window was opened.

The live delivery regression kept terrain streaming, ambient spawning, enemy
AI, player attacks, projectiles and pickups running. The first six cases
started at 2:30 with 80 ordinary enemies; the last ran continuously from 0:00.
All reached 4:30, delivered one complete two-rank enclosure, retained bounded
population and all six reward identities, and earned exactly one champion
scroll. Stationary cases moved the hero zero units.

| Seed | Movement | Start | Complete arrival | Both ranks visible and blocking | Members |
| --- | --- | --- | --- | --- | --- |
| 714 | Stationary | 2:30 | 3:01 | 3:04 | 94 |
| 714 | Ordinary waypoints | 2:30 | 3:12 | 3:15 | 82 |
| 170218 | Stationary | 2:30 | 3:01 | 3:04 | 94 |
| 170218 | Ordinary waypoints | 2:30 | 3:20 | 3:23 | 82 |
| 131071 | Stationary | 2:30 | 3:01 | 3:04 | 94 |
| 131071 | Ordinary waypoints | 2:30 | 3:12 | 3:15 | 82 |
| 714 | Stationary | 0:00 | 3:01 | 3:04 | 94 |

Independent-schedule regressions also passed:

- Both ring events, all four champions and the Warden arrived while preceding
  scheduled enemies remained alive. A late-dispatch case skipped to 13:00
  with no earlier dispatches and still delivered all four champions, both
  enclosures and the Warden. Only actual champion deaths then earned the four
  scrolls; repeated callbacks did not duplicate or automatically collect them.
- Two complete enclosures retained all 220 members, anchors, paths and slots
  during 30 seconds of concurrent movement. Both became active; 3,160,500
  cross-group body comparisons found no overlap. Asterion and the Warden each
  began warned attacks with other major enemies alive. A separate check
  confirmed that champions still obey their shared warning reservations.
- The Hound champion and four escorts arrived 1,370 units from the stationary
  hero outside an intact 150-member enclosure. The earlier preferred lanes
  were too close to its shields; the farther placement preserved every shield
  and at least 51.654 units of body clearance.
- Three replacements of a deliberately missing champion preserved its original
  escorts and reward identity without accumulating escorts. Later champions
  and the Warden still arrived. Full ambient capacity, pause, rebasing, run
  reset, duplicate suppression and deferred-placement cases also passed.

Evidence is under `Saved/Validation/RingDelivery194`, including the final native
report, log, copied-profile report and each Shipping visual report. These are
bounded automated checks, not a complete human playthrough or a performance
benchmark. Delivery fixtures use 100,000 health and finish the visible first
champion through a scripted real damage call; schedule-independence fixtures
use flat ground and clock jumps. They establish delivery and reward behavior,
not ordinary survival difficulty or success on every terrain seed. A genuinely
blocked enclosure can still wait for safe ground.

The following final Shipping captures use normal gameplay zoom. Their enlarged
health values belong only to disposable QA fixtures:

![Three-second arrival warning at 1920 by 1080](Images/RingDelivery194-Warning-1920.png)

![Both active ranks visible to the stationary hero at 1600 by 900](Images/RingDelivery194-NormalView-1600.png)

Release: `Releases/ChroniclesOfStyx-0.19.4-ringfix-Windows-x64.zip`.
`Package.json` records **466,288,579 bytes**, 34 packaged files, successful ZIP
CRC verification, and no private or development files.

SHA-256: `3254c805c39a64507d71aee57b179b20840d02683a6650d6a45642326c9addc2`.
