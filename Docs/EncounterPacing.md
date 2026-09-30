# Shores of Styx encounter progression

Chapter II now has its own twenty-minute desert schedule and map-local tuning.
See [The Ashen Dunes](AshenDunes.md). The timings and baseline described below
remain the Shores of Styx rules.

The encounter work keeps one infinite map and the fifteen-minute default. The director includes persistent pursuit, fixed major-enemy durability, a safe final reward collection window, and four guaranteed combat Power Scroll rewards. Profile fields, ordinary gear rarity/drop tables, trial rewards, character weapon restrictions, and talent ownership remain compatible. The four designated combat rewards replace only their bound enemies' equipment awards; their XP, obols and secondary drops remain unchanged. XP uses the separate tier table documented in `ExperienceAndSites.md`.

## Timeline

`RogueEncounterDirector` evaluates six equal chapters: The Silent Shore, The Bronze Watch, The Wild Hunt, Procession of the Lost, The Broken Phalanx, and The Ferryman's Due. Their ambient enemy pools revisit shields/ranged enemies, pursuers, spirits/gorgons, and mixed formations with different emphasis. Chapter durations scale with `RunDuration` for short diagnostic runs.

The opening minute retains its previous ordinary reinforcement rate. From 60 to 120 seconds, a smooth ramp reaches twice the previous rate. Restless Host adds 10% of this new baseline per rank, up to 50% at rank five, through that same ramp. The ordinary population ceiling is 360 at rank zero and 540 at rank five. These are actual run seconds, even in shortened diagnostic runs.

Before 14:00, each ninety-second beat ends with fourteen seconds of reduced reinforcement. Recovery waves still contain one shade; after the opening ramp their interval is one second at base difficulty and two-thirds of a second at Restless Host rank five. Ordinary reinforcements ramp from one toward four per wave, subject to the population ceiling. The first twelve seconds after each major beat reduce ambient reinforcement while its formation enters. Existing enemies remain dangerous; recovery never erases a crowd or grants free health.

From 14:00 through 14:59, the **Final Surge** requests eight enemies every 0.10 seconds at base difficulty, or every 0.0667 seconds at Restless Host rank five, from the final chapter's mixed pool. It has no recovery or collection-grace reduction, including the former quiet final twenty seconds. Fractional frame time carries into the next interval so higher rates are not lost to frame boundaries; long hitches and failed ambient requests do not queue catch-up waves. Trials, Asterion and the Warden retain their lower ambient population ceilings; scheduled formations have separate reserved room and independent clocks. Shared hostile-attack spacing remains, but one major enemy no longer disables another enemy's attacks. The surge does not increase ordinary enemy health. These are requested reinforcements; visible density and performance must be measured with actual enemy movement and combat.

As of 0.19.4, scheduled events have independent clocks. Neither a living enemy,
an earlier missing event, a trial, collection grace nor a boss arrival is a
prerequisite for another scheduled event. Each pending event retries its own
failed placement; it does not consume or replace another event's identity.
Pause and choice screens still freeze the run clock.

Two Closing Ring opportunities are due at 20% and 60% of run duration (3:00 and
9:00 normally). Both remain distinct if overdue, and the second does not wait
for the first to break. Each creates two concentric circular ranks with a fixed
world center and bounded local adjustments around scenery. In 0.19.5 both ranks
must begin fully offscreen, accounting for complete elevated sprites, current
camera zoom and aspect ratio. Intact neighbors stand shoulder to shoulder with
separated bodies and no passable gaps. The formation advances into view through
ordinary movement, retaining its circular ranks and earned openings.

Initial neighboring centers are at most 84 units apart for 30-unit shield
bodies. During movement, local spacing can flex to 100 units and relax back
toward 84: the resulting 40-unit body gap is narrower than the player's
48-unit diameter. A larger terrain detour is bounded at 168 units and accepted
only when solid scenery seals the physical gap. It is not permission to leave
an open lane between shields. Both ranks retain separate nested circular paths,
and intact shield bodies cannot overlap while negotiating these bends.

Placement and final commitment avoid terrain, the player and other intact
shields that block player movement. Ordinary enemies retain their existing
pass-through and soft separation behavior; their presence does not veto the
whole ring transaction. No ordinary actors are moved, deleted or replaced to
make room. This distinction keeps a dense ambient crowd from delaying an
otherwise safe scheduled ring while preserving solid shield separation.

The approach is the warning. There are no arrival ground bands, decals,
indicators or translucent materialization. The close-range fallback from 0.19.4
is removed. Placement remains all-or-nothing and requires a safe approach into
a stationary player's view. A site that cannot fit both complete offscreen
ranks and their approach leaves that event pending, including during the
Warden encounter. Never reshape it into a rectangle, spawn only one rank,
erase scenery, cross deep water or teleport shields close to the player.

Dense ranks reserve up to 360 members per enclosure and 720 across the two
opportunities, independently of the ordinary population ceiling. This is a
capacity allowance for supported zoom and aspect ratios, not a fixed spawn
count. Actual counts follow radius and shoulder spacing. The major-encounter
allowance and ordinary timed formation allowance remain separate. Placement
failure retries only that event and never delays another scheduled arrival.

Ring placement work is divided into bounded game-thread slices so a complete
motion search need not finish in one frame. Observed player movement and the
estimated planning duration can shift the candidate search location ahead.
This forecast selects candidates only: final commitment rechecks the actual
current player, full-sprite offscreen placement, ground, solid shields and
visible approach. A stale or unsafe plan stays pending rather than bypassing
those checks.

Each opportunity can retain up to eight complete, unpublished routes for less
than 30 playing seconds while continuing its search. Reuse requires the same
current-world checks. Unloaded required terrain, rebasing, run resets and
changes to the camera or arena invalidate affected plans. A successful arrival
clears the opportunity's remaining plans and cannot create a second formation.

Ordinary timed waves use several compositions, including elite escorts, closing shield rings and bat spirals. Elite escort formations include:

- Bronze Company: a Bronze Revenant with shield skeletons ahead of archers. Before the archer unlock, ordinary skeletons fill the rear slots.
- Hound Pursuit: a Minotaur with four hounds, increasing to six in later chapters.
- Lost Procession: an Oracle escorted by skeletons, spirits and a hound.

The complete group approaches from one flank with separated lanes. The opposite half of the screen is left open at entry. This is a spawn formation; the existing enemy movement and target selection take over as combat develops. There is no persistent shield-to-archer protection buff.

Ordinary timed formations have their own due times and do not wait for living
elites, rings, trials or champions. Authored scheduled capacity is separate from
the ordinary reinforcement allowance so a full ambient crowd cannot consume it.
Existing trial abandonment rules still apply; walking outside for eight seconds
can end a trial. A failed spawn never counts as a kill or trial success.

### Guaranteed Power Scroll encounters

Every run plans exactly four combat Power Scroll rewards, independently of the difficulty setting's ordinary elite frequency. Their earliest arrival times in the default fifteen-minute run are:

| Time | Designated encounter | Reward |
| --- | --- | --- |
| 1:30 | Bronze Company elite | One Power Scroll |
| 5:00 | Asterion | One Power Scroll |
| 7:30 | Lost Procession elite | One Power Scroll |
| 10:30 | Hound Pursuit elite | One Power Scroll |

All four times scale by `RunDuration / 900`. Asterion retains his safe visible
arrival, introduction and attacks. The other three designated formations must
successfully create their elite before any escorts; neither a shield ring nor
a bat wave may substitute for that elite. Blocked escort positions can remain
empty. A failed elite placement leaves that reward pending and creates no
partial escort-only reward encounter.

Each designated beat is persistent and independent. All four can coexist if
earlier champions remain alive. A late or failed earlier arrival cannot delay a
later beat; each failed placement retries after one playing second. Another
enemy's warning, projectile or attack is not an event-dispatch prerequisite.
The shared attack-warning spacing still regulates combat once actors arrive.
Waiting major warnings use first-in, first-out order so earlier-ticking
ordinary enemies cannot continually take every available warning slot. One
ordinary warning is allowed after a major warning before the next queued major
gets its turn. Expired or no-longer-valid requests leave the queue. Warning
durations, shared spacing and the Warden's separate cadence are unchanged.

Each designated defeat retains collection grace for ambient pressure outside
the Final Surge, but that grace does not postpone another scheduled event.
Defeat is recorded against the exact bound actor and its stable run reward, so
duplicate callbacks cannot issue another scroll, kill, XP or coin award.
Removing an actor without defeating it retries that encounter rather than
awarding or skipping it. Ordinary elites, trial guardians and other enemies
retain their normal equipment rules.

The four combat rewards accompany two exploration scrolls created for the run. A defeated champion's scroll is placed on reachable dry ground; placement can remain pending while distant terrain is unloaded or nearby candidates are blocked. Scroll collection, presentation and placement are separate from encounter completion. Pauses freeze encounter time and retry clocks. Run cleanup clears the bindings and pending rewards, and a new descent allocates new reward identities.

`RunSeed` records the initial seed. `-RogueRunSeed=131071` requests a reproducible diagnostic seed; run IDs remain unique reward identities. The chapter/formation selection is a pure function of seed and time. Ambient choices use a separate encounter stream so they do not consume item or boon choice rolls. A seed is not a recording of player inputs or a guarantee of identical combat outcomes.

## Warden

The Warden is due after fifteen minutes regardless of earlier enemy arrivals,
champion defeats, trials or reward collection. Earlier scheduled actors and
pending encounters remain intact with their original reward identities; boss
arrival does not defeat them or grant their rewards. Arrival attracts
already-earned XP and obols through their streaming-safe ledgers and secures
already-earned equipment, including unloaded drops. Hearts, consumables and
Power Scrolls keep deliberate collection. Arrival never heals the player or
refills dodges. Background reinforcements become a small shade trickle; existing
scheduled enemies remain dangerous. New world interactions wait until the
Warden is defeated.

The Warden uses a dedicated arrival search within the actual camera's combat view instead of the ordinary offscreen reinforcement spawn. Terrain-resolved candidates must remain clear for its collision radius and at least `clamp(camera width * .4, 280, 330)` units from the hero (304 at the closest supported zoom, 330 at default and far zoom). The first valid edge candidate retains its full 2.4-second vulnerable introduction. If no visible safe location exists, the scheduler leaves the existing encounter intact and retries after one second; it never falls back to an unseen boss that summons could attack before the player can see it.

The Warden has three health phases: above 66%, 33–66%, and at or below 33%. It must complete at least one full pattern per phase. Until then, damage stops at the next phase boundary (66%, 33%, then 1 health). This applies to direct hits, damage over time and instant-defeat pickups. Once the pattern finishes, the hold ends; no extra invulnerability timer is added. Phase changes advance one phase at a time and provide the existing 1.0-second recovery. Initial required patterns are Grave Seals, Ferryman's Wake, and the three Grave Seals. Damage above a threshold remains effective, and blocked overkill is neither credited nor saved for a later automatic hit.

| Attack | Warning and damage geometry | Response |
| --- | --- | --- |
| Grave Seals | 1.3-second warning; one captured 165-unit circle in phases 1–2, three captured 145-unit circles in phase 3 | Leave the marked ground; locations do not follow later movement |
| Soul Tithe | 1.25-second initial warning; 2/3/4 expanding rings with 20/24/28 radial slots by phase, separated by 0.9/0.9/0.8-second warnings; 64-degree fixed escape passage | Reach the open passage on dry ground; projectiles travel at 330/350/370 units per second |
| Ferryman's Wake | Added in phase 2; 1.4-second warning for a captured 620-unit cone with a 34-degree half-angle | Move beside or behind the Warden |
| River of Souls | Added in phase 2; 1.4-second initial warning, then 6/8 successive two-arm fan releases, each warned for 0.55 seconds; the arms step 22 degrees counterclockwise on screen | Follow the open passage or cross behind a passing arm; phase 3 overlays a sparse ring on releases 1 and 5 while preserving the same passage |
| Oarbreaker | Three three-ray aimed bursts at 420 units per second; 1.15-second initial warning and 0.65 seconds before each later burst | Leave the captured lanes; all bursts retain their original direction despite player movement |

Phase one uses seals, tithe, Oarbreaker, tithe. Phase two introduces its wake immediately and adds the sweeping fan; phase three introduces its three seals then the combined ring/fan pattern. A full sequence ends in 1.9, 1.6, or 1.35 seconds of recovery by phase. During warnings and recovery the Warden does not deal incidental contact damage. Recovery also stops its movement, allowing spear and summon builds to retaliate. Ground attacks can damage active allies, once per cast even where seal circles overlap. Summon maintenance still replenishes losses normally. The existing pixel-stepped filled ground warnings preview the actual projectile lanes; their directions and difficulty multishot come from the same captured list as the release. Essential warnings remain independent of optional combat-effect strength.

Ring and fan passages are captured once per sequence. Their candidate destinations must be reachable by a full-radius walking segment through production water, bridges and terrain. A blocked lateral route keeps the current lane clear. Oarbreaker requires a reachable destination outside every captured projectile ray, otherwise it becomes a ring with an open passage. Challenge multishot is cut out of the passage after adding its extra rays. A failed warning allocation omits the corresponding projectile. These bullet-hell additions apply only to the final Warden (stable enemy kind 5); ordinary enemies, elites, Asterion, and their existing projectile tuning are unchanged. See `RogueWardenPatterns` and `RogueWardenPatternTests` for the bounded authoring and verification.

Captured origins, targets, escape points and seal circles shift together during infinite-world rebasing. Warning actors and unreleased volley pulses are removed on interruption, phase transition and death. Already-fired projectiles retain their captured damage and finish their normal flight, even when their source is destroyed or begins another pattern. Victory and run reset explicitly clear remaining hazards. Pauses freeze the complete sequence and projectiles. Existing nonboss telegraphs acquire a shared reservation before starting: large warnings and their immediate release cannot be stacked by multiple heavy enemies, and aimed volleys are staggered. A living boss or miniboss does not suppress other enemies' special attacks; those attacks retain their own warning reservations. The Warden's separate attack sequence remains unchanged.

## Persistent pursuit

Living enemies are never destroyed for distance. After at least 2.4 seconds of sustained movement, a three-second path history must cover at least 240 units (or 20% of camera width) with net displacement at least 88% of path length. Short retreats and local circles do not qualify. The oldest targets must be behind the travel direction, at least 950 units away (or 95% of camera width), and completely outside the viewport including their elevated art. World rebasing translates path history with all actors; menus pause its clock.

Every 0.75 seconds, the director can relocate at most three existing actors and at most one elite/boss. It tries at most eight actors and sixteen candidate positions per actor. Destinations occupy a forward sector rather than surrounding the player: outside the actual camera rectangle, at least 650 units from the hero, terrain-resolved and separated from enemies and allies. An unsuccessful placement retains the actor and waits at least 1.5 seconds to retry. A successful actor cannot re-enter again for twelve playing seconds. Active trials suspend pursuit so their local objectives remain coherent.

Re-entry calls the original actor's world-offset path. It does not initialize, clone, heal, despawn, grant rewards, consume reward randomness, or reset phase/status/attack timers. Warnings, committed charges and unfinished attack animations prevent relocation until the attack finishes. Bosses use the same policy; the previous arbitrary distant-boss reposition and ordinary distance culling are removed.

## Fixed durability and final rewards

The Bronze Revenant, Minotaur and Oracle have base health 480, 720 and 570 respectively, with their existing stage and elapsed-time multipliers. This siege revision halves Warden base health from 54,000 to **27,000**, retaining the elapsed-time factor and 3× Warden stage multiplier. At exactly 900 seconds and default difficulty, this gives approximately **193,154 health**, down from 386,308. Extra difficulty and the existing elapsed-time factor still apply; hero damage and summon count do not scale its health. The introduction remains 2.4 seconds, subject to the brief first-pattern health floor. A 90–150 second fight is the balance target, not an established result without measured runs.

Warden death stops encounter time, clears remaining living hostiles and hostile projectiles without rewards, and blocks damage, new attacks, reinforcements, pursuit and world interactions. Its guaranteed gear is secured as before. Its single tiered XP record receives targeted attraction and uses ordinary physical crystal travel, one collection sound and ordinary level-up choices. Results wait for at least three playing seconds, the actual boss crystal's arrival, and resolution of any pending gift choices. Pausing does not consume the timer; abandoning cancels pending victory. Other previously dropped XP remains available during this brief window but is not globally auto-awarded.

## Telemetry integration

GameMode begins `URogueRunReport` after the run seed and hero are initialized, and finishes it after run rewards are tallied. Enemy direct damage records actual health removed after resistance, vulnerability and execute modifiers, capped by remaining health. The strongest active bleed retains its originating source and summon ownership. A combined primary/Rend bleed splits only its recorded actual health loss according to the captured portions; it does not create extra damage ticks. Outbound enemy contact, charge, gaze, volley and Warden damage carry explicit source IDs.

## Verification boundaries

`ProjectRogue.Encounters.SeededChaptersAndRecovery` checks chapter coverage, seed stability, scaled timing, recovery bounds, formation size/elite counts and phase thresholds. `ProjectRogue.Encounters.WardenPhasesWarningsAndSafety` uses an isolated world to check captured warnings, movement escape, safe melee recovery, vulnerable phase transitions, phase-three seals, rebasing, cancellation and shared attack-reservation expiry.

These tests are implementation checks, not a claim of human playtest balance. Full-run feel, encounter difficulty, and the Warden's challenge with earned progression require observed runs and friend feedback. Build and rendered validation results belong in the milestone's final validation report.

`ProjectRogue.Powers.FourEncounterScrollScheduleAndRewards` exercises an accepted world trial across a missed cue, collection grace, a full actor budget, pause, lost-actor retry, late encounters after the deadline, exact-actor equipment replacement, normal XP/obols, duplicate defeat callbacks, reset and difficulty-independent proportional timing. Warden arrival is independent of all four defeats and of scroll collection. This is an authored regression test; its presence alone does not record a passing run. The current Closing Ring acceptance and its recorded results belong in `RingApproach-0.19.5.md`; earlier warned-arrival captures document the superseded 0.19.4 behavior.

`ProjectRogue.Encounters.WardenVisibleArrivalAndBlockedRetry` exercises the real deadline scheduler on authored terrain at two logical locations and the closest/default/farthest supported zoom. It checks visibility before repositioning, safe distance, terrain clearance and preserved introduction. A deliberately narrower-than-supported camera fixture verifies deferred placement and a successful retry when space becomes available. Warning colors use restrained warm red/orange values to retain detail beneath the HUD's essential outlines.

`ProjectRogue.Encounters.PursuitPreservesIdentityCombatStateAndRewards` exercises slow directional travel at far zoom, short retreats/circling, actual actor re-entry, exact boss state retention, viewport/terrain safety, bounded batches and retry, cooldowns, attack commitments, rebasing, pause and single-death rewards. `ProjectRogue.Encounters.FixedEliteAndWardenDurability` verifies authored stage endpoints and independence from hero damage. `ProjectRogue.Encounters.VictoryWaitsForSafeRewardCollection` checks normal physical boss XP flight, pending gift resolution, pause safety, frozen encounter time, no additional hostile damage/spawns, once-only rewards and abandonment. These new tests are authored for the milestone build; do not interpret their presence as a recorded passing run.
