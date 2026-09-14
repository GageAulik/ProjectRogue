# Curved pursuit, boss patterns and shared equipment

September 13, 2026: the local editor development build succeeded in
`Saved/Logs/Build-CurvedFlightSharedGear-03.log`.

Whirl Bats pursue the moving player along counterclockwise curves using their own
bounded movement and steering, with physical-contact attacks. Skeleton rings keep
their previously established fixed world center. Hostile skeletal archers first
become eligible at 90 actual run seconds, including company support, commander
reinforcements and cursed-altar ambushes. Allied archers are unaffected.

The final Warden adds repeated expanding rings, counterclockwise sweeping fans,
committed aimed bursts and a final-phase ring/fan combination. Captured escape
routes account for terrain and challenge multishot. Each released warning retains
its fully filled frame before the next warning starts. These projectile additions
are exclusive to the Warden; health and ordinary enemy attack tuning are unchanged.

Account-wide equipment uses save version 10. All characters inspect the same owned
items while keeping separate loadouts and weapon compatibility. Shared forge,
favorite and lock changes propagate; salvage protects every equipped reference.
The active hero's live stats refresh after forging through another character view.

## Verification

- Native02: 125 tests passed, zero failures or warnings, none skipped by the runner.
  The explicitly supplied copied-profile audit ran with three real backup fixtures.
- Formation01: 78 rendered checks passed. Captures and sampled trajectories cover
  stationary curved approach, running/turning pursuit, fixed skeleton rings,
  contact damage, shield behavior and coins. Flight source is unchanged since this
  check; Native02 also rechecked the final compiled movement behavior.
- Gear02: 192 rendered interaction checks passed at 135% reading scale, including
  real drag/drop, equipment, filters, sorting, pagination, tooltips, salvage,
  shared forge acceptance and live active-character stat refresh.
- Warden02: 34 rendered checks passed, with nine production-ground captures of
  warnings, traveling projectiles, recovery and the combined final-phase pattern.

The native suite also checks the 90-second archer boundary across 64 seeds and
four run durations, central spawn gating, commander support, allied archers,
warning lifecycle, pause, rebasing, cancellation, contact-only flight, projected
counterclockwise motion and actual swept projectile escape paths.

The current player's version-nine backups each retain exactly 160 items, 1,101
Obols, four character records, all five talent-purchase records and all equipment,
XP, charges, difficulty and reward receipts. No version-nine talent reset or refund
occurs. The older workspace version-eight fixture retains its 187 items and its
preexisting historical talent refund of 2,400 Obols. Each migration produced a byte
exact original backup, preserved the expected full records and reloaded correctly.

Results and representative images are indexed in
`Saved/Validation/CurvedFlightSharedGear/Final/Validation.json`. Original backups
are in `Saved/Backups/Before-CurvedFlight-SharedGear-20260913`.

The normal game was reopened afterward with the user's profile. Its startup log
confirms migration to version 10; the automatically retained version-nine backup
exactly matches the validated post-close source. The saved character selection
is preserved. `Final/Validation.json` records the migration and exact-backup check.

These checks establish behavior and presentation, not human difficulty balance.
The existing baked portal frames morph without a coherent angular progression;
they were preserved. Procedural orbit/spin direction uses the shared counterclockwise
convention. The earlier ground-chunk black-band issue remains a separate documented
rendering concern in `WaterCrossings.md`.
