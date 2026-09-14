# Shores of Styx encounter progression

The encounter work keeps one infinite map and the fifteen-minute default. This pass adds persistent pursuit, fixed increases to major-enemy durability, and a safe final reward collection window. Profile fields, gear rarity/drop tables, trial rewards, character weapon restrictions, and talent ownership remain compatible. XP now uses the separate tier table documented in `ExperienceAndSites.md`.

## Timeline

`RogueEncounterDirector` evaluates six equal chapters: The Silent Shore, The Bronze Watch, The Wild Hunt, Procession of the Lost, The Broken Phalanx, and The Ferryman's Due. Their ambient enemy pools revisit shields/ranged enemies, pursuers, spirits/gorgons, and mixed formations with different emphasis. Chapter durations scale with `RunDuration` for short diagnostic runs.

Each ninety-second beat ends with fourteen seconds of reduced reinforcement: one shade every two seconds. The final twenty seconds also use this recovery policy. Existing enemies remain dangerous; recovery does not erase a crowd or grant free health. Normal reinforcements ramp from one per second toward three per .30-second wave, subject to the existing total actor budget. The first twelve seconds after each major beat reduce ambient reinforcement further while its formation enters.

Beginning at ninety seconds, major waves use one of three compositions with exactly one elite and four to six regular escorts:

- Bronze Company: a revenant or minotaur with shields ahead of archers.
- Hound Pursuit: a revenant or minotaur with four hounds, plus a late harpy.
- Lost Procession: an Oracle behind shields and spirits.

The complete group approaches from one flank with separated lanes. The opposite half of the screen is left open at entry. This is a spawn formation; the existing enemy movement and target selection take over as combat develops. There is no persistent shield-to-archer protection buff.

The director waits for an existing elite to be defeated before adding another timed elite. It does not accumulate missed waves. An active world trial takes priority, lowers background reinforcement, reserves room for trial guardians, and defers timed formations and the Warden. Ending or abandoning a trial grants eight seconds before a deferred major encounter. Existing trial abandonment rules still apply; walking outside for eight seconds can end a trial. A failed spawn never counts as a kill or trial success.

`RunSeed` records the initial seed. `-RogueRunSeed=131071` requests a reproducible diagnostic seed; run IDs remain unique reward identities. The chapter/formation selection is a pure function of seed and time. Ambient choices use a separate encounter stream so they do not consume item or boon choice rolls. A seed is not a recording of player inputs or a guarantee of identical combat outcomes.

## Warden

After fifteen minutes and any active trial/grace period, the Warden dismisses the ordinary crowd and hostile projectiles without kill or item rewards. Already dropped XP and gear remain available. New background pressure is restricted to shades, one every 2.8 seconds with a maximum crowd of 24 including the boss. New world interactions wait until the Warden is defeated.

The Warden uses a dedicated arrival search within the actual camera's combat view instead of the ordinary offscreen reinforcement spawn. Terrain-resolved candidates must remain clear for its collision radius and at least `clamp(camera width * .4, 280, 330)` units from the hero (304 at the closest supported zoom, 330 at default and far zoom). The first valid edge candidate retains its full 2.4-second vulnerable introduction. If no visible safe location exists, the scheduler leaves the existing encounter intact and retries after one second; it never falls back to an unseen boss that summons could attack before the player can see it.

The Warden has three health phases: above 66%, 33–66%, and at or below 33%. Each transition cancels its previous windup and gives a 1.0-second vulnerable opening. There are no mandatory invulnerability gates.

| Attack | Warning and damage geometry | Response |
| --- | --- | --- |
| Grave Seals | 1.3-second warning; one captured 165-unit circle in phases 1–2, three captured 145-unit circles in phase 3 | Leave the marked ground; locations do not follow later movement |
| Soul Tithe | 1.25-second initial warning; 2/3/4 expanding rings with 20/24/28 radial slots by phase, separated by 0.9/0.9/0.8-second warnings; 64-degree fixed escape passage | Reach the open passage on dry ground; projectiles travel at 330/350/370 units per second |
| Ferryman's Wake | Added in phase 2; 1.4-second warning for a captured 620-unit cone with a 34-degree half-angle | Move beside or behind the Warden |
| River of Souls | Added in phase 2; 1.4-second initial warning, then 6/8 successive two-arm fan releases, each warned for 0.55 seconds; the arms step 22 degrees counterclockwise on screen | Follow the open passage or cross behind a passing arm; phase 3 overlays a sparse ring on releases 1 and 5 while preserving the same passage |
| Oarbreaker | Three three-ray aimed bursts at 420 units per second; 1.15-second initial warning and 0.65 seconds before each later burst | Leave the captured lanes; all bursts retain their original direction despite player movement |

Phase one uses seals, tithe, Oarbreaker, tithe. Phase two introduces its wake immediately and adds the sweeping fan; phase three introduces its three seals then the combined ring/fan pattern. A full sequence ends in 1.9, 1.6, or 1.35 seconds of recovery by phase. During warnings and recovery the Warden does not deal incidental contact damage. Recovery also stops its movement, allowing spear and summon builds to retaliate. Ground attacks can damage active allies, once per cast even where seal circles overlap. Summon maintenance still replenishes losses normally. The existing pixel-stepped filled ground warnings preview the actual projectile lanes; their directions and difficulty multishot come from the same captured list as the release. Essential warnings remain independent of optional combat-effect strength.

Ring and fan passages are captured once per sequence. Their candidate destinations must be reachable by a full-radius walking segment through production water, bridges and terrain. A blocked lateral route keeps the current lane clear. Oarbreaker requires a reachable destination outside every captured projectile ray, otherwise it becomes a ring with an open passage. Challenge multishot is cut out of the passage after adding its extra rays. A failed warning allocation omits the corresponding projectile. These bullet-hell additions apply only to the final Warden (stable enemy kind 5); ordinary enemies, elites, Asterion, and their existing projectile tuning are unchanged. See `RogueWardenPatterns` and `RogueWardenPatternTests` for the bounded authoring and verification.

Captured origins, targets, escape points and seal circles shift together during infinite-world rebasing. Warning actors, remaining volley releases and Warden-owned projectiles are removed on interruption, phase transition and death. Starting another pattern clears the previous projectile field after its recovery window. Pauses freeze the complete sequence and projectiles. Existing nonboss telegraphs acquire a shared reservation before starting: large warnings and their immediate release cannot be stacked by multiple heavy enemies, and aimed volleys are staggered. Boss combat suppresses nonboss special attacks.

## Persistent pursuit

Living enemies are never destroyed for distance. After at least 2.4 seconds of sustained movement, a three-second path history must cover at least 240 units (or 20% of camera width) with net displacement at least 88% of path length. Short retreats and local circles do not qualify. The oldest targets must be behind the travel direction, at least 950 units away (or 95% of camera width), and completely outside the viewport including their elevated art. World rebasing translates path history with all actors; menus pause its clock.

Every 0.75 seconds, the director can relocate at most three existing actors and at most one elite/boss. It tries at most eight actors and sixteen candidate positions per actor. Destinations occupy a forward sector rather than surrounding the player: outside the actual camera rectangle, at least 650 units from the hero, terrain-resolved and separated from enemies and allies. An unsuccessful placement retains the actor and waits at least 1.5 seconds to retry. A successful actor cannot re-enter again for twelve playing seconds. Active trials suspend pursuit so their local objectives remain coherent.

Re-entry calls the original actor's world-offset path. It does not initialize, clone, heal, despawn, grant rewards, consume reward randomness, or reset phase/status/attack timers. Warnings, committed charges and unfinished attack animations prevent relocation until the attack finishes. Bosses use the same policy; the previous arbitrary distant-boss reposition and ordinary distance culling are removed.

## Fixed durability and final rewards

The Bronze Revenant, Minotaur and Oracle have base health 480, 720 and 570 respectively (formerly 320, 480 and 380), plus a fixed multiplier from 1.0 at run start to 1.3 at its deadline. Existing time-based difficulty still applies. The Warden base health is 6500 (formerly 2800), approximately 15,500 at the normal fifteen-minute deadline. Damage, resistance, hero output, equipped items and summon count do not change these multipliers. The introduction remains vulnerable for 2.4 seconds and phase transitions remain vulnerable. The later bullet-hell pass changes attack patterns without increasing health; a single run's victory timestamp does not establish its exact boss-fight duration. Durability and recovery changes need normal-rule runs and human feedback.

Warden death stops encounter time, clears remaining living hostiles and hostile projectiles without rewards, and blocks damage, new attacks, reinforcements, pursuit and world interactions. Its guaranteed gear is secured as before. Its single tiered XP record receives targeted attraction and uses ordinary physical crystal travel, one collection sound and ordinary level-up choices. Results wait for at least three playing seconds, the actual boss crystal's arrival, and resolution of any pending gift choices. Pausing does not consume the timer; abandoning cancels pending victory. Other previously dropped XP remains available during this brief window but is not globally auto-awarded.

## Telemetry integration

GameMode begins `URogueRunReport` after the run seed and hero are initialized, and finishes it after run rewards are tallied. Enemy direct damage records actual health removed after resistance, vulnerability and execute modifiers, capped by remaining health. The strongest active bleed retains its originating source and summon ownership. A combined primary/Rend bleed splits only its recorded actual health loss according to the captured portions; it does not create extra damage ticks. Outbound enemy contact, charge, gaze, volley and Warden damage carry explicit source IDs.

## Verification boundaries

`ProjectRogue.Encounters.SeededChaptersAndRecovery` checks chapter coverage, seed stability, scaled timing, recovery bounds, formation size/elite counts and phase thresholds. `ProjectRogue.Encounters.WardenPhasesWarningsAndSafety` uses an isolated world to check captured warnings, movement escape, safe melee recovery, vulnerable phase transitions, phase-three seals, rebasing, cancellation and shared attack-reservation expiry.

These tests are implementation checks, not a claim of human playtest balance. Full-run feel, encounter difficulty, and the Warden's challenge with earned progression require observed runs and friend feedback. Build and rendered validation results belong in the milestone's final validation report.

`ProjectRogue.Encounters.WardenVisibleArrivalAndBlockedRetry` exercises the real deadline scheduler on authored terrain at two logical locations and the closest/default/farthest supported zoom. It checks visibility before repositioning, safe distance, terrain clearance and preserved introduction. A deliberately narrower-than-supported camera fixture verifies deferred placement and a successful retry when space becomes available. Warning colors use restrained warm red/orange values to retain detail beneath the HUD's essential outlines.

`ProjectRogue.Encounters.PursuitPreservesIdentityCombatStateAndRewards` exercises slow directional travel at far zoom, short retreats/circling, actual actor re-entry, exact boss state retention, viewport/terrain safety, bounded batches and retry, cooldowns, attack commitments, rebasing, pause and single-death rewards. `ProjectRogue.Encounters.FixedEliteAndWardenDurability` verifies authored stage endpoints and independence from hero damage. `ProjectRogue.Encounters.VictoryWaitsForSafeRewardCollection` checks normal physical boss XP flight, pending gift resolution, pause safety, frozen encounter time, no additional hostile damage/spawns, once-only rewards and abandonment. These new tests are authored for the milestone build; do not interpret their presence as a recorded passing run.
