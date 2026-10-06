# Mourning Causeway — Chapter III

## World layout and discoveries

The Mourning Causeway is a predominantly straight bridge extending indefinitely in both directions over spectral depths. It uses the existing camera and world XY movement plane. Its world +X axis reads from the lower left toward the upper right on screen. The player starts at logical `(0,0)`. The former X = −24,000 and +24,000 boundaries are no longer ends or invisible movement barriers. In the October 6 source pass, finite discoveries and their corresponding authored courts move to three times their previous longitudinal distance; their lateral placement stays on the deck. The existing broken-coping gaps remain. Additional 2,048-unit-long courts repeat every 6,144 units, beginning at X = ±30,720. They add room to maneuver without repeating discoveries or unique rewards.

The central deck is 1,800 units wide. Three continuous movement lanes, centered on Y = −500, 0 and +500, remain open in both directions. Wider marble courts extend to Y = ±1,440 at objectives and intermediate landmarks. Quiet limestone paving, continuous raised parapets, capped posts, thick deck sides and connected piers and arches distinguish the bridge from the Shores and the Dunes. The spectral water and mist below the deck are scenery, not traversable floor. Broken coping removes real outer-edge floor without severing the three inner lanes.

The wider courts deliberately provide lateral room and opportunities to flank the advancing processions. The narrow core can be blocked by their intact shoulders; the map does not promise a sealed enclosure at every platform. Killing a member leaves its actual slot open.

`RogueCausewayWorld` is the shared logical-space definition for floor rectangles, gaps, clamping, movement resolution, route planning and finite sites. Arena rendering subtracts gaps and overlapping floor rectangles from that definition. Collision remains valid outside the currently streamed chunks; loading a new chunk cannot create or remove the bridge boundary. Movement, dodges and flight stay within its real lateral edges. The existing 25-chunk streaming window and 24,576-unit local-origin rebase threshold bound presentation and precision during routine long-distance travel. No camera change is part of this map.

Architecture queries a bounded neighborhood with a two-module halo before
clipping into chunks. Complete natural boundary runs determine arch spacing,
so courts have open interiors, chunk joins create no extra walls, and revisits
restore the same supports without caching an ever-growing world. All masonry
is decorative and outboard of the existing floor.
Foreground coping is lower than the far wall to preserve combat visibility.
Stone, river and mist coordinates retain their logical origin across rebasing.
Enemy overhead bars and contact shadows now resolve the actual visible body,
including Causeway art; the hidden legacy sprite cannot suppress them.

| Discovery | Logical position | Run effect |
| --- | --- | --- |
| Memorial Brazier | (−55,296, +1,160) | Adds 0.3 seconds to Aeacus's recovery after an attack. |
| Memorial Brazier | (+13,824, −1,160) | Same benefit; stacks with the other braziers. |
| Memorial Brazier | (+59,904, +1,160) | Three lit braziers grant 0.9 seconds in total. |
| Sealed Funerary Alcove | (−36,864, −1,160) | Eight obols and eight raw experience, once. |
| Sealed Funerary Alcove | (+27,648, +1,160) | Same finite reward. |
| Sealed Funerary Alcove | (+50,688, −1,160) | Same finite reward. |
| Bell of the Silent Watch | (−18,432, 0) | Optional Gatebreaker Titan with three Oathbound Hoplites. Clear the court for 30 obols and 24 raw experience. |
| Shrine of the Crossroads | (−9,216, +440) | Existing shrine choice rules. |
| Shrine of the Crossroads | (+36,864, −440) | Existing shrine choice rules. |
| Ambrosial Spring | (+13,824, +1,080) | Existing choice of +1 Life regeneration per second or +20 Maximum Life for this run. |

The braziers do not heal, grant items or create additional power rewards. The alcoves and optional court do not award equipment or Power Scrolls. Ordinary defender death rewards remain subject to the game's existing enemy reward rules. The court follows the existing one-attempt trial rules: stay within 600 units, with eight seconds outside the court before abandonment. Leaving and returning after abandonment cannot restart or repay it.

Exactly three braziers, three alcoves, one optional court and two regular shrines are defined. New chunks do not generate additional discoveries. Stable logical chunk identities own their consumed/completed state; actor destruction, streaming and manual world rebasing do not restore rewards. A new run resets these records. The braziers' count is exposed to the boss recovery calculation through `GetCausewayBrazierCount()`; the alcove count and guardian completion are exposed to achievements.

Each new discovery uses measured Causeway prop art and the existing ground-shadow/lighting path. Memorial braziers start unlit; activation adds an animated spectral flame and a restrained blue light. The lit state returns when a consumed brazier streams back in. Earlier maps keep their existing site presentation.

## Power rewards and reachability

The two exploration Power Scrolls use the courts at X = ±23,040. Two Divine Sparks use the distant courts at X = ±110,592. These are exactly three times the October 2 source distances of ±7,680 and ±36,864 respectively: **200% farther** means the previous distance plus twice that distance. The Causeway Chalice is the Spark's vessel art; **Divine Spark** remains the collectible and currency name. The Spring is on the positive-side court at (+13,824, +1,080). Routes are calculated in logical bridge coordinates and converted to current local coordinates for actors and indicators.

Each Spark owns an independent reward ID, collection state, route and nearby actor. Its off-screen indicator has a separate negative marker ID and yellow outline. Either side can be collected first. Each collection grants one Spark, for two total; spending one does not remove the other pickup or erase collection progress. The Shores have no Spark; the Dunes have one. Three committed upgrades are still required before a power may evolve, and each parent power still accepts only one Evolution.

Each chalice remains sealed until its five guardians are defeated: one Oathbreaker Captain, one Grave Cantor, two Oathbound Hoplites and one Winged Keres. These local encounters have their own ten-actor reserve across both rewards and never occupy a scheduled champion or formation slot. They give no additional Power Scrolls. Surviving guards retain their health and logical positions across streaming. A guard lured more than 1,200 units from its home walks back within 450 units after its committed attack and recovery finish; it stays active during that return. Other off-screen guards stop simulating when the player leaves the encounter and resume on approach. Only real deaths clear their persistent slots; failed or unexpectedly removed actors retry without healing or rewarding an unfinished slot. Cleared and collected states survive streaming and rebasing.

All discoveries, both Scroll approaches, both Spark courts and the Spring have routes through the shared bridge definition. The route helper respects both signs of the longitudinal axis. It uses the center lane when a direct diagonal would cross a gap or miss a side court.

Evolved damage follows the [fractional parent-component contract](Fractional-AscensionCoverage.md) across all chapters: each transformed event starts from 10% of its corresponding current parent hit, tick or summon strike. Ordinary upgrades continue strengthening that parent reference. There is no additional multiplier based on upgrade count. The coefficient remains internal; ability behavior and clearly labeled base reference values appear in the interface. Collection-route measurements must account for both travel and guardian combat; the distance change alone does not establish a completion-time guarantee.

## Mourning Idol pursuit and blast

Ordinary white Mourning Idols are aggressive attackers. They approach the player
from outside the screen without a ranged stand-off distance. Within 230 units,
an available attack can commit while visible: the priest plants for a one-second
warning, then releases **Mourning Blast** in its fixed 420-unit circle. The
outline and filling warning match the damaging footprint. The blast lands once
for 2.2 times the priest's contact damage, followed by a 0.3-second impact pose
and 0.65-second recovery before pursuit resumes.

Leaving the circle, using existing dodge immunity or breaking line of sight
provides the existing avoidance paths. The short impact pose is not a lingering
damage field. The priest still has the independent close-range melee channel.
Its former ally-damage blessing and support tint are removed completely; it
does not heal allies. Actual summoned anchors and conductors remain stationary
constructs even though they share the same underlying enemy kind.

## Encounter schedule

The main crossing lasts 25 minutes, followed by a mandatory five-minute Last Passage. Aeacus arrives at **30:00**. This is thirty minutes before the boss fight, not a twenty-five-minute run or an optional overtime mode. Defeating Talos on the Ashen Dunes unlocks Chapter III.

| Time | Independent scheduled event |
| --- | --- |
| 1:00 | Two Funeral Processions begin on opposite sides of the traveler's captured logical position: 46 Hoplites per side, two rows of 23. |
| 2:30 | Oathbreaker Captain; guaranteed Power Scroll on defeat. |
| 7:00 | Funeral Charioteer; guaranteed Power Scroll on defeat. |
| 12:00 | Gorgon Oracle; guaranteed Power Scroll on defeat. |
| 17:00 | Cerberan Gatekeeper; guaranteed Power Scroll on defeat. |
| 20:00 | Condemned Host: Gorgon Seers, Phalanx Marshals and Grave Cantors join ordinary waves. |
| 22:00 | Additional Gorgon Oracle, without a Power Scroll. |
| 25:00 | Last Passage: Erinys Executioners, Gatebreaker Titans and Eclipse Hierophants enter the mix. |
| 27:00 | Additional Cerberan Gatekeeper, without a Power Scroll. |
| 30:00 | Aeacus arrives independently of all previous encounters and surviving enemies. |

Twelve-enemy companies add pressure at 6:00, 10:00, 15:00, 19:00, 22:00, 24:00, 26:00, 28:00 and 29:00. Each company has six Hoplites, four Arbalists and two specialist enemies appropriate to its stage. These arrivals begin beyond the visible play area and approach along the bridge. Each scheduled slot records delivery once; killing an actor never refills its slot. Failed placements retry independently without cancelling later events.

The procession event captures one logical X anchor when first due, with both
formations beginning 23,000 units away. They retain their original run-clock
convergence toward that court by minute 25. Delayed members and rebasing preserve
the same anchor and permanent slots. Companies, champions and Aeacus place near
the actual traveler, including beyond either former end; neither distance nor
revisiting a module resets an event or creates another reward.

Ordinary pressure begins with one arrival per 0.9 seconds and grows to groups of six per 0.21 seconds, subject to the population cap and the selected difficulty's spawn-rate modifier. Chapter density increases from 1.0× to 1.8×, while its separate health multiplier rises from 1.45× to 2.2× across the run. Veteran and apex enemies supplement the core roster rather than replacing every ordinary enemy. Their mechanics and counterplay are documented in `CausewayCombat.md`.

Major enemies and finite formations use reserved population budgets. The final boss never requires a previous champion, formation or extra elite to die. Boss arrival reduces fresh ordinary reinforcements without deleting existing enemies, uncollected rewards or unresolved fights. The four designated champions and two starting Scrolls remain the only six acquisition opportunities. Weapons remain separate, and ordinary level-ups cannot acquire independent powers.

## World validation coverage

The focused native tests are:

- `ProjectRogue.Causeway.World.InfiniteFloorLanesGapsAndObjectiveRoutes`: travel through both former ends and beyond ±100,000, three continuous lanes, real gaps, unique site identities and distant objective routes.
- `ProjectRogue.Causeway.World.StreamingCollisionRebaseAndMapIsolation`: production terrain selection, bounded 25-chunk streaming, component budgets, consistent collision, deterministic reconstruction, rebased site actors/markers and preserved Shores/Dunes branches.
- `ProjectRogue.Causeway.World.FiniteDiscoveryLedgerGuardianAndSpring`: one-time gifts, no added equipment or Scrolls, actual guardian kills, finite trial completion, rebase/revisit persistence and new-run reset.
- `ProjectRogue.Causeway.World.TwoIndependentChalicesStreamingRebaseAndPayment`: both collection orders at distant courts, sealed collection rejection, five real guardian defeats, independent reserved population, survivor health through streaming/rebase, unexpected-removal retries, separate routes/markers, copied or stale callback rejection, two exact payments, unchanged eligibility and one Evolution per parent. Earlier-map allowances are zero for the Shores and one for the Dunes.

The following results are historical October 1 evidence, not validation of the October 6 source changes. The October 1 integration compiled successfully with Unreal Engine 5.8.2. Build07 contains the final padded-frame art correction. The native evidence combines Native01, Regression01, Retry01 and ArtFinal01 under `Saved/Validation/MourningCauseway/Runs`. Retry01 passed all 26 focused tests with zero warnings, resolving the three initial failures; ArtFinal01 then passed all 18 Causeway tests after the final art correction.

The initial failures were test expectations: observing ring arrival after actors had already moved, expecting immunity during an independent contact attack, and expecting unloaded XP to merge without proving a clear route. The corrected tests preserve the full movement, combat and conservation checks. Original reports remain available. Logical floor and actor checks do not substitute for the separately recorded rendered review or a complete human playtest.

The final merged October 1 reports contain 137 distinct passing test identities. `Visual1600-03` and `Visual1920-02` each saved 25 actual-game captures with 198 fixture checks and zero failures. These cover all roster members in idle/warning/release poses plus objectives, terrain, processions and XP. The final review is `Saved/Validation/MourningCauseway/Final/Review.html`; it preserves earlier failed reports and links their focused passing reruns. That validation session did not produce or publish a playable package and did not establish a complete thirty-minute human balance pass.

## Native experience workload comparison

`ProjectRogue.Causeway.Experience.NativeConsolidationWorkloadComparison` writes `Saved/Validation/MourningCauseway/XPComparison.json`. It supplies the same seeded positions and raw amounts for 1,000- and 10,000-drop cases, with a stationary hero and a 256-actor limit. A development-only switch disables compaction while leaving the current ledger, spatial index, actor pool and presentation paths identical. This is an approximation of unmerged workload cost, not a historical binary comparison.

The report separates spawn cost from 64 sampled presentation-refresh costs after asset priming and eight warmups. It records median/p95 refresh milliseconds, remaining ledger records, active and pooled actor counts, actual candidate checks and merges, and exact conservation of outstanding raw experience. Timings exclude the report's inspection work. It does not simulate pickup flights, run a renderer/GPU comparison, or establish gameplay frame rate. Desktop load is uncontrolled.

The completed Native01 comparison retained all 55,000 raw XP from 10,000 drops in both variants. With consolidation enabled, the record count fell to 256 and the full 256-actor field remained visible. Median/p95 refresh cost was 0.061/0.102 ms with consolidation, versus 1.657/2.868 ms without it. Total insertion cost for the entire 10,000-drop batch was 53.44 ms with merging; that added insertion work is reported separately rather than hidden by the steady-state improvement. This is a CPU ledger measurement, not an overall FPS claim. The raw report lives under the isolated Native01 User/Saved validation folder.
