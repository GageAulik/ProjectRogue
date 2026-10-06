# Chapter III: Causeway combat

Implementation source: `RogueCausewayCombat.cpp`, with captured footprints in
`RogueCausewayCombat.h`. This roster appends kinds 25–41. Existing Shores and
Dunes identities, tuning, attack selection and animation bindings are unchanged.
Causeway ordinary, veteran and apex roles remain ordinary population identities.
Only the four Scroll champions are elite; Aeacus is a major boss.

| Kind | Enemy | Attack and counterplay |
| --- | --- | --- |
| 25 | Oathbound Hoplite | Narrow committed spear lane. Flank its directional physical guard; the guard drops during active attacks and recovery. |
| 26 | Sepulchral Arbalist | One long captured bolt path. Step aside or use terrain cover. |
| 27 | Winged Keres | Warned dive along a captured capsule. The moving head, not the whole lane at release, deals damage. |
| 28 | Mourning Idol | Aggressive pursuer at 125 units/second, including while off screen. At 230 units from the player it plants for a one-second warning, then releases one 420-unit radial blast for 2.2 � contact damage. Leave the captured circle, dodge its release or use terrain cover. The 0.3s impact flash deals no late-arrival damage; 0.65s recovery exposes the priest before pursuit resumes. It grants no ally buff. |
| 29 | Chain Bearer | Creates one visible breakable Burial Anchor. After its 1.1s tell, the chain slows by 25% for at most three seconds within the marked 260-unit reach. Break the anchor, leave its reach or take cover to break the chain permanently. |
| 30 | Funerary Colossus | Wide forward reap with an exposed rear. |
| 31 | Gorgon Seer | A captured narrow gaze escalates at 0.6, 1.2 and 1.8 seconds of continuous exposure. Leave the cone or take cover to reset exposure; the gaze ends after 2.1 seconds. |
| 32 | Phalanx Marshal | Captured advance plus two outward bolt lanes. Its raised guard also coordinates nearby Hoplites within 240 units, reducing their frontal physical damage from 35% to 21% of the original hit. Flank them, break line of sight, kill the Marshal or attack during recovery. |
| 33 | Grave Cantor | Spends one nearby real corpse receipt on one warned resurrection. A returned enemy starts at half Life, cannot yield rewards or another receipt, and disappears when its Cantor is removed. Cancellation never refunds the receipt. |
| 34 | Erinys Executioner | Two separately warned swings: a long narrow cut followed by a wide shorter sweep. Each new aim has its own full tell. |
| 35 | Gatebreaker Titan | Three transverse falling lanes with safe strips. Idle frontal armor halves physical damage within 70 degrees; tells, attacks and recovery expose it. Its ordinary 12% physical resistance remains. |
| 36 | Eclipse Hierophant | Creates two visible destructible conductors during a full 1.15s tell. Their lanes cross for 0.45s. Breaking a conductor removes only its lane; breaking both prevents the crossing. |
| 37 | Oathbreaker Captain | Alternates a two-step cone combination with a shield rush. Recovery exposes its guard. |
| 38 | Funeral Charioteer | Alternates two separately aimed charges with a four-path curved barrage. |
| 39 | Gorgon Oracle | Alternates a long gaze cone with three captured circles surrounding a safe central gap. |
| 40 | Cerberan Gatekeeper | Alternates three separated maw cones with a hollow ring and outward bolt fan. |
| 41 | Aeacus | Four distinct patterns with one, two and three warned steps across its health phases. |

Base stats are centralized in `RogueCausewayCombat::Archetype`. The spawn director
owns stage health/damage scaling, arrival timing, density, optional elite variants
and the four Scroll encounter assignments. Source IDs use
`Enemy.<stable Causeway name>.Melee`, `.Pattern`, `.Gaze` and `.Volley`.

## Damage, warnings and lifetime

Ground warnings and damage query the same captured circle, lane, cone, ring or
capsule. Shapes encode the hero-center collision envelope; attacks do not add a
hidden player-radius expansion. Terrain clips lanes and projectile paths; line
of sight additionally protects victims behind cover. Curved projectile previews
use the same six-segment path and radius as the released `ARogueDunesBolt`.
Each path draws one joined outer boundary, without internal segment divisions.
All warnings are essential analytic geometry and remain available when optional
effects are reduced. Warning geometry never follows a dodge after commitment.

Ordinary strikes stay active for 0.25s and can contact each victim once during that
window. Charges last 0.65s and query only their actually swept head, inside the
captured warning. Each combo step receives a new full warning. Ordinary tells are
at least 0.85s; champion tells are at least 1.05s, and Aeacus's ordinary tells are
1.15s. Reinforcement calls use 1.25s.

All roles retain the existing independent immediate-contact strike. Contact does
not change the special cast serial, clock, captured geometry or primary pose.
Enemy attacks retain the shared warning admission budget. Pausing freezes casts,
recovery, contact and projectiles. Rebasing translates origins, endpoints, pending
shots and reinforcement positions without changing directions or elapsed clocks.

Released projectiles survive the caster's next attack, cancellation, death and
destruction. Existing projectile expiry, terrain collision, dodge checks and
run/victory teardown remain authoritative. Cancelling a pending attack removes
its warning and unreleased projectiles without crediting phase completion.

Aeacus maintains at most six living adds and can summon at most twelve over its
whole lifetime. Those adds are only Oathbound Hoplites or Winged Keres and cannot
recursively summon. Every add carries
`IsCausewaySummoned()` for source-aware reward and population accounting, uses the
normal spawn budget, and is dismissed when its caster is removed. Failed spawns
do not consume Aeacus's finite successful-spawn budget.

Cantors instead consume real eligible ordinary deaths recorded by `Enemy::Die`.
The world/run-local ledger holds at most 64 unclaimed receipts for 20 run seconds,
stores logical coordinates for rebasing, and consumes the nearest receipt within
520 units immediately when the tell begins. Each Cantor gets one attempt, and a
cancelled or blocked resurrection cannot refund it. Constructs, summoned enemies,
returned enemies, champions, bosses and recursive support casters never produce
receipts. The real first death retains ordinary rewards; returned bodies and all
constructs suppress XP, loot, defeat credit and gameplay on-kill procs.

Anchors and conductors use original measured static Causeway prop art at small
world sizes and remain normal targetable enemy actors with 45 × difficulty Life.
They never move, perform contact attacks or generate rewards. Each bearer owns
at most one anchor; each Hierophant owns at most two conductors. Owner removal,
cancellation, expiry and completed patterns remove them. A broken anchor leaves
at most 0.1s of its slow refresh, without clearing another source's slow. The
tether never pulls, stuns or teleports the hero. Its live link supplements the
essential fixed reach boundary; reduced optional effects retain that boundary.

Ordinary white Mourning Idols reuse their existing articulated walking, warning,
release and recovery frames. They now pursue directly through the old ranged
stand-off band, including while outside the combat view. The view check gates
attack commitment only, never approach. They retain their identity, Life and
rewards in normal distant pursuit. A committed blast and its recovery remain
planted against displacement, preserving the captured circle. Movement resumes
after recovery while the next attack countdown continues; at uninterrupted close
range, the earliest warning-to-warning cycle is 2.7 seconds. Anchors and conductors
share the stable kind ID but remain stationary constructs and never qualify for
pursuit or displacement.

Gaze exposure deals 0.35, 0.55 and 0.85 × contact damage at its three stages, with
10%, 20% and 35% slow on successful hits. Each victim tracks continuous exposure
independently. Existing dodge and hit-immunity rules remain authoritative. The
stages exceed ordinary 0.55s hit immunity. A long frame coalesces newly earned
tiers into one ordinary damage call with their summed strength and highest slow,
rather than discarding later tiers to immunity created within that same frame.
It still respects existing dodge and immunity and never banks blocked damage.
Mourning Idols no longer amplify any ally damage. The former support multiplier
and its contact, ground, gaze and projectile integrations have been removed;
Phalanx Marshal guard coordination remains unchanged.

## Aeacus

The four patterns are Judgement Lanes, Weight of Souls, Gate of Night and The
Accused. They use separated longitudinal lanes, captured circles around a safe
gap, hollow rings with bent volleys, and bounded reinforcements respectively.
The third phase adds a fourth Judgement lane; each pattern has one, two or three
steps according to phase. Every step preserves its complete warning interval.

Burst damage can immediately reach the next threshold. Crossing the 66% and 33%
boundaries requires completion of one actual finite pattern in the preceding
phase. The final phase retains one Life until its first pattern completes. There
is no separate invulnerability timer, healing, deferred damage bank or immortal
reinforcement prerequisite. Completing the final required pattern removes the
remaining floor, allowing normal defeat.

Every full pattern grants at least 2.1s of exposed recovery. Each activated
Causeway brazier adds 0.3s, up to three braziers. This reward makes the damage
opportunity longer and never adds an invulnerability lock.

## Funeral procession

Each side has two ranks of 23 Oathbound Hoplites, with 78-unit shoulders. The
formation keeps its original 46 slots for the whole run. The outer bodies seal
the narrow 1,800-unit core against the hero's actual swept clearance; broad
courts deliberately permit terrain flanking. Dead members leave lasting gaps.

Actors exist at their distant logical starting positions (±23,000) from the
scheduled 60-second arrival. Their fixed run-clock targets approach ±500 by
25 minutes, with the second rank 78 units behind, then hold. Movement is swept
and speed bounded at every distance, including long frames; approaching the
formation never teleports it. Slows and obstructions can delay actual bodies
behind those targets. Pauses freeze movement and rebasing translates the same
permanent anchors. Contact and warned abilities remain available while marching;
ordinary hero pursuit and pursuit recycling are disabled for these members.

## Authored art and verification

Art keys match the exact stable kind names above without spaces. The combat
binding calls `RogueCausewayArt::Configure` and `RogueCausewayArt::Pose`; the adapter
owns measured frame regions and foot anchors. Ordinary/champion sheets use 16
poses; Aeacus uses 24. Combat chooses idle/walk, warning, release, recovery and
death poses. Main casts retain their pose during incidental contact damage.
Legacy diagnostic sprites are a missing-art fallback, not final Causeway art.

`Scripts/measure_causeway_art.py` records source hashes, connected alpha bounds,
ground-contact pivots and one fixed canvas per sheet. Ordinary enemies use an
effective 48-pixel longest canvas axis, champions 64, Aeacus 80 and static props
64. `Scripts/import_causeway_art.py` imports unchanged PNGs and clones the Dunes
animation material into the Causeway folder. The clone preserves its lighting
and coarse sampling while applying up to four measured cuts for disjoint foreign
fragments. Every cut is checked to remove zero pixels belonging to the pose.
The existing Dunes material is never changed. The Chalice marker applies a yellow
silhouette edge to the same 64-pixel sampled canvas as its world pickup.

The October 1 import contains 21 unchanged source textures and two isolated
materials, representing 284 measured frames. `Saved/CausewayArtImport.json`
records verified source hashes and imported paths. The asset-only Python
commandlet completed successfully in `Saved/Validation/Causeway/ArtImport02`;
the engine also logged its default DDC as read-only and used the explicitly
requested memory-cache fallback. That cache error affected the engine's summary,
not the completed Python import or asset saves. These import checks do not
constitute native rendering approval.

The first rendered review prompted a presentation correction: the cast-to-release
transition preserves each species' palette, while ordinary damage/status feedback
still applies. Neutral exposure lifts the Keres, Chain Bearer, Titan and Hierophant
without changing their authored hues or pixel budgets. Art-only standing heights
are 126 units for the Colossus, 144 for the Titan and 190 for Aeacus; collision and
attack dimensions are unchanged. Every pose retains its measured fixed canvas.
Causeway-only warning materials retain amber tether fields at 9% active interior
opacity, with damaging fields at 16% and a restrained real-hit lift. Their 86%
borders remain distinct. The priest now uses a hostile red-orange warning and
impact instead of a harmless green support field. Its essential outline and cast
fill use the exact damaging radius; there are no interior arrows or decorative
lines. Previous chapters keep their original warning materials. Rendered evidence
must be reviewed for the changed priest attack.

`DebugBeginCausewayAttack(Attack, Phase)` is available to development tests and
visual capture tools. Public getters expose the captured footprints, attack ID,
step, phase, recovery, art key and pose. Aeacus attack IDs are 0–3; champion IDs
are 0–1; ordinary roles use ID 0. `Phase=0` keeps gameplay phase selection;
1–3 explicitly stage a boss phase for capture.

Focused native coverage is registered as:

- `ProjectRogue.Causeway.RosterGeometryAndCounterplay`
- `ProjectRogue.Causeway.ProjectileAddsAndAeacusLifecycle`
- `ProjectRogue.Causeway.CoordinationArmorAndAggressiveIdol`
- Five `ProjectRogue.Causeway.Corpses.*` receipt-ledger tests

These cover all identities, warning/geometry agreement, immediate contact during
casts, pause, rebase, cancellation, safe gaps, shield flanking, orphaned projectiles,
bounded adds, phase progression, final vulnerability, permanent procession slots,
far-distance/long-frame movement, physical core-edge blocking and casualty gaps.
They also cover real corpse consumption, resurrection reward suppression,
destructible anchors/conductors, tether escape, gaze escalation/reset, coordinated
guard and Titan armor openings. The priest regression follows actual off-screen
pursuit and approach through the old stand-off ranges into a naturally committed
blast, verifies no warning damage, actual release damage, safe outer boundary,
dodge and cover, no late-arrival or repeated impact damage, pause/cancellation,
recovery movement and unchanged stationary constructs. Real ally contact damage
is unchanged by active priests.
The October 1 editor integration compiled successfully. The focused Causeway
combat tests passed again in `MourningCauseway/Runs/Retry01`, including the
windup-to-release palette and warning-style checks. The integrated review links
the original and final native reports rather than replacing earlier evidence.

The rendered fixture shows every roster member beside the hero in idle, warning
and release states, plus both chalices, a procession, a dense enemy field,
consolidated XP, a lit brazier and the bridge endpoint. It captures the first
authored attack and Aeacus's third phase; it is not footage of every pattern,
every phase transition, or a complete thirty-minute run. Native geometry tests
cover those additional patterns. Moving-crowd readability and full-run difficulty
remain human-playtest checks. See the integrated review for final resolution
coverage and retained capture evidence.


The opt-in `-CausewayIdolOnly` selection of the existing unattended visual audit
captures five production-camera scenes: two walking poses, early warning, late
warning and impact. Those captures use the real automatic close-range attack
commitment and verify that Life is removed only in the impact sample. The fixture
uses a transient profile and extra hero Life to prevent defeat from interrupting
the visual comparison; it is not a full-run difficulty or reaction-time test.
