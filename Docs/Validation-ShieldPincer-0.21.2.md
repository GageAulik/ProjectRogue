# Shield Pincer verification — 0.21.2-pincer

## Implementation

Ashen Dunes has two independent opportunities at 500 and 990 seconds (8:20
and 16:30), scaled only for shortened developer runs. Placement continues an
incremental plan each tick; rejected plans retry after 0.75 seconds until 550
or 1,050 seconds. An undelivered event expires rather
than joining a backlog in the finale. Delivery/expiry, attempts and arrival
times are included in the playtest report. All state resets with the run.

Ordinary timed formation opportunities from 35 seconds before through 65
seconds after each pincer cue are substituted. Ambient spawning, Power Scroll
champions, Closing Rings, Final Surge and Talos retain their existing clocks.
Only the Ashen Dunes receives these changes. The six Power Scroll opportunities
and ordinary shield-enemy reward rules are retained.

Each event consists of two four-row walls oriented horizontally in the camera's
ground basis. At the default 1,500-unit view, 21 columns per row produce 168
guards. At the widest supported preference the count is 232. Both complete
walls are planned and spawned atomically, with a separate bounded reservation
for both opportunities; ordinary enemies cannot consume it. Living survivors
retain their allocation after shield break or formation release.

The planner uses bounded outward row offsets around actual loaded terrain,
body clearance and intact shoulder links. Before publishing a pair it checks
the full approach using the same ordered-column movement solver as live guards.
Planning advances in short slices and rejects stale or no-longer-offscreen
placements. Moving-player plans forecast the captured anchor from observed
movement and measured planning time, then recheck the actual current viewport
before spawning. Rebasing shifts both pending plans and live anchors consistently.
Live movement respects terrain, the player, other shields and original
neighboring slots. Arrival is shoulder to shoulder; advancing ranks can bend
and separate locally around scenery instead of locking the entire wall against
a pillar. Casualties do not renumber
survivors, and the spacing rule preserves a player-sized opening at a broken
slot. Intact ranks resist displacement; broken shields restore ordinary
behavior. Approach speed is 38 units per second, with a 60-second formation
lifetime. The player is not forcibly moved by the formation.

Existing desert bodies, shields, shadows and close-strike animation are reused.
No new art, sprite sampling change, gameplay camera change, arrival decal or
intact-member melee decal is introduced. Diagnostic overview captures widen
only the audit camera and restore normal zoom for gameplay-size inspection.

## Results — September 27, 2026

Editor compilation succeeded (`Saved/Validation/ShieldPincer/Editor05.log`).
The initial wider rebuild retained the existing unrelated `RogueArtPreviewAudit`
uninitialized-`Top` warning; this pass does not change that subsystem.

The final focused native suite passed **7/7**, with zero warnings or failures,
in 29.05 seconds. Evidence: `Saved/Validation/ShieldPincer/Native03/index.json`
and `Native03.log`.

- Pincer geometry across widths 1,107 / 1,500 / 2,184 and aspects 4:3 / 16:9 /
  21:9; eight complete rows, viewport span, clear offscreen placement.
- Both cues, once-only atomic delivery, dedicated capacity with an earlier
  Closing Ring alive and the ordinary population full, no additional acquisition
  rewards, expiry on impossible ground, pause, streaming, rebasing and run reset.
- Real shield/body collision, walking and dodge obstruction, broken and defeated
  original slots, a traversable four-row breach, and formation release.
- Real streamed desert: all eight ranks enter view, remain terrain-clear, and
  both fronts reach 55.4 / 54.2 units from the stationary hero by 50 seconds.
- Moving-player delivery: 130 scheduler ticks at 60 Hz, 283.5 units/second,
  614.3 units traveled, full offscreen delivery at run time 502.17 seconds.
  The first stale plan is rejected; its duration informs the successful retry.
- Existing six-scroll / champion / finale schedule, shared melee protection,
  independent Closing Ring delivery, persistent ring gaps and immutable reports.

Two offscreen rendered reviews passed **23/23 checks each**, saving five frames
each at actual 1600x900 and 1920x1080 resolution. Both used the default 1,500-unit
gameplay camera; only the overview frame widens the diagnostic camera. Evidence:

- `Saved/Validation/ShieldPincer/View1600v4User/Saved/Validation/ShieldPincer/View1600-v4/`
  — seed 714, delivered at 501.1 seconds; fronts reach 54.3 / 54.6 units by 40 seconds.
- `Saved/Validation/ShieldPincer/View1920v5User/Saved/Validation/ShieldPincer/View1920-v5/`
  — seed 913767912, delivered at 501.2 seconds; fronts reach 54.3 / 84.2 units by 40 seconds.

Inspected the offscreen arrival, eight-row overview, approach, contact and
broken-shield lane. Existing coarse desert art and visible attacks are retained;
no formation decals are present. The final forecast change is covered by
Native03 and the 1920 review; the 1600 review precedes that admission-only change.

Earlier checks caught rows stalling on scenery. The final solver permits local
depth separation around obstacles while retaining horizontal column order and
earned openings. A legacy bat fixture was also corrected to keep its combat
clock monotonic rather than rewind it underneath shared cooldowns.

Scripted actor/sprite/warning updates averaged 2.67 / 2.74 ms, with p95 values
4.83 / 4.72 ms in these two reviews. These timings exclude the renderer, hero,
ordinary director and normal engine scheduling; they are **not** a frame-rate
benchmark. Audits hold ordinary spawns and player attacks, use disposable
profiles and scripted shield damage, and do not replace a full-run human
playtest. No broad character-balance simulations were repeated.

## Shipping package

Shipping build, cook, stage and archive succeeded in 75.74 seconds
(`Saved/Validation/ShieldPincer/Shipping.log`). All 451 recorded source/config/
desert-art input hashes remained unchanged during the build.

Release: `Releases/ChroniclesOfStyx-0.21.2-pincer-Windows-x64.zip`.
The package contains 34 runtime files, required notices and runtime prerequisites;
four development metadata files were excluded. ZIP CRC verification passed,
and no saves, logs, source or private development folders were included.
Evidence: `Saved/Validation/ShieldPincer/Package.json`.

- ZIP size: 492,961,520 bytes; expanded runtime: 643,424,444 bytes.
- SHA-256: `98cff42cb0875be62ac6f7cb74e51d63808f0e97971b499f1b2a7e9538e62652`.
- The project launcher now prefers 0.21.2, with 0.21.1 and earlier fallbacks
  preserved. The finished package was not launched, as requested.
