# Closing Ring approach — 0.19.5

## Intended behavior

Each Closing Ring creates two complete circular ranks of shield skeletons
entirely outside the current gameplay viewport. The ranks stand shoulder to
shoulder and advance into view through ordinary movement. Their approach is
the warning: no arrival ground decals, bands, indicators or translucent
materialization. The close-range fallback from 0.19.4 is removed. Existing
shield artwork, camera projection and ordinary attack warnings are retained.

Initial exclusion includes the complete elevated sprite and contact shadow at
the current zoom and aspect ratio. Candidate centers account for the unequal
clearance above and below the sprite's feet; this does not relax the final
offscreen check. Both ranks must have a safe approach into a stationary
player's normal view. Successful placement alone is insufficient if the
formation remains permanently parked beyond the camera on suitable ground.

The formation keeps two distinct nested circular ranks with small local terrain
bends. Intact shields block passage; breaking shields or defeating their
owners in both ranks creates an escape route. Surviving members do not refill
earned openings. A rank cannot become a rectangle, loose crowd or partial arc.

## Geometry and movement

- Initial neighboring centers are at most 84 world units apart for shield
  bodies of radius 30. During movement, spacing can flex to 100 and relax back
  toward 84; the resulting 40-unit body gap is narrower than the player's
  48-unit diameter.
- Wider local links, up to 168 units, require solid scenery to seal the physical
  gap. They cannot leave a passable lane in an intact rank. Terrain and shield
  body separation remain mandatory throughout the approach.
- A ring moves atomically only after checking its sweep against other blocking
  shields. Solid escorts outside the ring also check their movement against
  intact ring members. This symmetric rule prevents either side from walking
  through the other. Shield break releases the block; the existing outward
  escape from an already-overlapping contact remains available.
- Ordinary nonblocking enemies retain pass-through and soft separation. Their
  presence cannot veto the whole ring transaction. No ordinary actor or escort
  is teleported, removed or replaced to make room.

Placement and final commitment avoid terrain, the player and other intact
shields. Deep water and solid scenery are never erased or crossed to deliver a
ring. A narrow bridge, river bank or obstructed site may not admit both ranks
and their approach. That event stays pending until suitable ground is available;
this is not a promise of immediate delivery at every terrain position.

## Planning and independent schedules

Placement work is divided into bounded game-thread slices. Candidate selection
can forecast from observed movement and estimated planning duration, but final
commitment always rechecks the actual current player, complete sprite exclusion,
ground, solid shield occupancy and visible approach. Validated contraction
targets offer several possible approach distances without relaxing these checks.

Each opportunity can retain at most eight complete, unpublished plans in absolute
world coordinates for less than 30 playing seconds. A previously occupied plan
can be reused only after the same full live commitment checks pass. Required
chunk unloading discards affected plans; changes to run, seed, camera dimensions,
body size, arena or world origin invalidate the search state. Run cleanup clears
it. Successful commitment clears that opportunity's retained plans, and the
existing event identity prevents a duplicate spawn or reward. Retained plans
do not reserve actors or publish a partial formation while waiting.

The two opportunities remain due at 20% and 60% of run duration, normally
**3:00 and 9:00**. Each owns its pending identity and retry clock. Four Power
Scroll champions, ordinary scheduled formations and the **15:00 Warden** keep
independent clocks. An earlier living, pending or blocked encounter cannot
postpone another event. Pause and choice screens freeze the run clock.

Dense rings reserve up to 360 members per enclosure and 720 across both
opportunities, separately from ambient, major-encounter and ordinary scheduled
allowances. These are ceilings, not fixed spawn counts. Ring deaths add no Power
Scrolls; all existing scroll opportunities, reward identities and saves remain.

Waiting major attacks receive turns in request order so earlier-ticking ordinary
enemies cannot consume every shared warning slot. An ordinary warning may follow
each major warning before the next queued major gets its turn; invalid requests
expire. Warning durations, shared spacing and the Warden's separate attack
cadence remain unchanged.

## Verification status

Release checks are **complete** for the scope documented below. Evidence is under
`Saved/Validation/RingApproach195`.

- `Editor28.log`: Development Editor build passed in 21.52 seconds. The existing
  unrelated C4701 warning in the art-preview code remains.
- `UAT28.log`: Shipping build, cook, stage and archive passed in 97.51 seconds.
  The archive is `Saved/Archive-Approach195-20260924-Final28/Windows`. Source
  comparison confirmed that only the two visual-audit files changed after
  revision 27; gameplay code is unchanged. The audit now ticks all living
  registered enemies instead of freezing external escorts during the capture.
- `Scheduler27/index.json`: **one passed, no warnings or failures**, including
  the retained-plan lifecycle. Its corresponding case also passed in the
  current `Encounters27` run.
- `Encounters27/index.json`: **32 passed, no warnings, failures or unrun tests**,
  completing in 693.37 seconds. This includes the solid-shield movement
  correction in both directions, shield-break release, unchanged pass-through,
  independent arrivals and all 24 camera/terrain matrix cases.
- `Full20/index.json` is the earlier 220-test baseline. All 188 unaffected
  non-encounter tests passed; the 32 encounter tests are covered by the current
  rerun above. That historical suite contained three encounter failures. This
  evidence combines an unchanged baseline with a current affected-suite rerun;
  it is not a claim that all 220 ran cleanly in one final invocation.
- `Full20-CopiedProfiles.json` passed five saved profiles, versions 6, 8, 9, 10
  and 11, with exact retained data, backup and reload checks and unchanged
  input files.
- `FinalAcceptance.json` maps all 32 current and 188 baseline native cases to
  their source reports, validates the 92 Shipping checks and five profile
  fixtures, and confirms the packaged executable matches the reviewed archive.

### Live delivery and Shipping review

The live-delivery regression in `Encounters27` passed all seven cases below.
Arrival means complete physical, opaque ranks committed with every sprite
offscreen; visibility means both ranks subsequently entered the gameplay view.
Times are playing seconds since run start; walking distances are world units.

| Seed | Movement | Start | Arrival | Both ranks visible | Members | Walk distance |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 714 | Stationary | 150 | 182.9 | 196.6 | 189 | 0 |
| 714 | Ordinary waypoints | 150 | 194.7 | 195.7 | 183 | 27,142.1 |
| 170218 | Stationary | 150 | 189.6 | 205.0 | 190 | 0 |
| 170218 | Ordinary waypoints | 150 | 227.3 | 227.9 | 190 | 28,721.1 |
| 131071 | Stationary | 150 | 182.8 | 200.2 | 185 | 0 |
| 131071 | Ordinary waypoints | 150 | 222.3 | 223.4 | 177 | 29,126.5 |
| 714 | Stationary | 0 | 182.5 | 196.2 | 189 | 0 |

Each case ran through 270 seconds with streaming, enemy movement and combat,
retaining six reward identities and exactly one earned champion scroll. The
first six started with 80 ordinary enemies; the final case ran from time zero.

`Shipping28Normal` at 1600×900 and `Shipping28TallMoving` at 1920×1200 each
passed **46 checks with no failures** in the actual archived executable. Their
reports and seven captures per run are under
`<label>User/Saved/Validation/UndertowRing/<label>`. Independent review of eight
arrival, normal-approach, overview and escape images found no ring-specific
visual defect: both ranks begin offscreen, approach as circular shield walls,
show no ring decals or materialization, and permit an earned two-rank breach.
Existing ordinary attack warnings remain intentional. Tests used offscreen
rendering and disposable profiles; the normal player build remains closed.

### Verified release package

Release: `Releases/ChroniclesOfStyx-0.19.5-approach-Windows-x64.zip`.
`Package.json` records **466,311,561 ZIP bytes**, 616,530,959 expanded bytes,
34 runtime files and four excluded development metadata files. ZIP CRC
verification passed, with no private or development files included. The package
comes from the reviewed Shipping28 archive; its gameplay code is identical to
the passed native revision. The normal player build was left closed.

SHA-256: `e6e49690de709dee27127c36c12a18c185037232a58223f200a2d018f6be2b4f`.

Earlier candidates are historical evidence only. The unopened build-21 package,
hash sidecar and report remain under `Shelved21`; its hash is not the final hash.

Automated fixtures use fixed seeds, enlarged health and, where documented, a
scripted real-damage champion defeat. They validate delivery and reward rules,
not ordinary survival balance, a complete human playthrough or frame-time
performance or delivery at every terrain position.
