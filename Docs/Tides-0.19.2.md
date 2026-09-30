# 0.19.2 — Undertow and closing rings

September 18, 2026. This update implements outward Undertow displacement and
repairs missing shield-ring encounters. Saved power, evolution, enemy and
reward identities are preserved.

## Confirmed causes

The ordinary encounter director recalculated the formation from the current
90-second window. A delayed ring had no stored identity, so trial/grace or
elite delays could replace it with the next formation. Power encounters and
elite deaths also moved the shared elite timer. The later authored ring was
subject to random substitution.

Placement tried eight rotations of one perfect circle and rejected the whole
attempt if any slot intersected terrain or another enemy. Even a successfully
placed ring could stall outside the view: its rigid contraction stopped every
member as soon as any one member encountered a prop.

## Intended behavior

Undertow hits and slows targets using their positions at cast time, then moves
eligible survivors away from the player. Deep Undertow retains its existing
distance bonus/cap and three-second vulnerability; Crushing Pressure uses the
pre-push inner-radius test. Effective area, terrain, elite/boss immunity and
intact-ring immunity apply consistently. Existing water artwork is reused.
The floor spiral expands across the affected area while three upright foam
accents move outward. Each accent is capped at 160 world units and retains
its aspect ratio, avoiding the screen-high foam column found during review.

Two authored enclosure opportunities are due at 20% and 60% of run duration
(3:00 and 9:00 of fifteen minutes). A deferred opportunity retains its identity;
missed requests coalesce instead of producing stacked catch-up waves. The four
Power Scroll champions and active trials retain priority. Rings reserve their
complete population budget and never award extra scrolls. Reset/boss cleanup
clears pending enclosure state.

## Validation

The production planner traces a closed, terrain-safe outline outside the
current view, rather than requiring a perfect circle through scenery. It
reserves up to 1.6 times the circular minimum population, validates every slot
before spawning, and rolls back the whole arrival if any actor cannot be made.
It plans at most 160 half-second movement frames. Each frame keeps neighboring
shields close enough to block passage, keeps bodies apart, and limits movement
to six world units. A blocked corner can hold while clear sections advance;
constraint rollback converges within the member count plus one passes.

An accepted plan must bring members into view and produce more than 60 units
of average inward approach within one minute. Unsafe or stalled plans defer
the same scheduled request. Live movement checks terrain and player contact
again before moving the group. Shared paths are relative to the fixed world
anchor, so rebasing translates the anchor once. Breaking a shield leaves its
original slot empty; surviving members are never renumbered into that opening.

The full native run passed 215 of 216 tests initially. The sole failure exposed
premature termination of the planner's constraint rollback at two terrain
seeds. After correcting that bound, all 28 encounter tests passed. All 216
unique native tests therefore have a passing result, with no unresolved
failures. Five copied save profiles passed exact retention, reload and
input-unchanged checks. Runtime checks use disposable profiles.
The final focused Undertow rerun also passed after adding bounded foam-size
and rendered outward-motion assertions; unrelated Hex Pulse motion is preserved.

At seeds 714, 170218 and 131071, production placement created complete rings
of 66, 66 and 72 members in approximately 32–35 ms. After 60 simulated seconds,
16–17 members were visible and average inward approach was 115–162 units.
The tests also verified clear ground, bounded movement, physical closure,
shield breaks, world rebasing, and actual scheduler delivery. All 12 minimum
and maximum zoom cases at 4:3, 16:9 and 21:9 delivered a complete approaching
ring within one or two reachable positions across two seeds.

Final packaged Shipping reviews passed 33 assertions each at 1600×900 (seed
714) and 1920×1080 (seed 170218). All twelve captures were visually inspected.
The three compact foam accents leave the caster readable through the early,
middle and late pulse. The actual encounter director delivers the enclosure,
its members approach into normal gameplay view, and a real shield break lets
the real player walk through the opening. The wider arrival overview is a
review-only camera; the production camera is unchanged.

Editor and final Shipping build/cook succeeded. The final cook reported zero
errors and warnings. Reports are under `Saved/Validation/Tides192`, including
`VerificationSummary.json`, `Encounters02`, `UndertowFinal`, and the `Final1600`
and `Final1920` disposable-profile visual folders. Representative final captures
are retained in `Docs/Images`. The new release was not opened for normal play.

The verified Windows x64 release is
`Releases/ChroniclesOfStyx-0.19.2-tides-Windows-x64.zip` (466,282,802 bytes).
It contains 34 runtime files; four development metadata files were excluded.
Required-runtime and ZIP CRC checks passed. No saves, logs or source files are
included. `Saved/Validation/Tides192/Package.json` records every packaged file.
SHA-256: `c582cf58a1a1b02565c6c3314ab76935568fc7d7f13536f751537901f7dd9dbb`.
