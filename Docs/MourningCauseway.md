# Mourning Causeway — Chapter III

## World layout and discoveries

The Mourning Causeway is a finite, predominantly straight bridge over spectral depths. It uses the existing camera and world XY movement plane. Its world +X axis reads from the lower left toward the upper right on screen. The player starts at logical `(0,0)`, midway between the two ends at X = −24,000 and +24,000. The 48,000-unit span supports exploration in either direction.

The central deck is 1,800 units wide. Three continuous movement lanes, centered on Y = −500, 0 and +500, remain open from end to end. Wider marble courts extend to Y = ±1,440 at objectives and intermediate landmarks. Quiet limestone paving, continuous raised parapets, capped posts, thick deck sides and connected piers and arches distinguish the bridge from the Shores and the Dunes. The spectral water and mist below the deck are scenery, not traversable floor. Broken coping removes real outer-edge floor without severing the three inner lanes.

The wider courts deliberately provide lateral room and opportunities to flank the advancing processions. The narrow core can be blocked by their intact shoulders; the map does not promise a sealed enclosure at every platform. Killing a member leaves its actual slot open.

`RogueCausewayWorld` is the shared logical-space definition for floor rectangles, gaps, clamping, movement resolution, route planning and finite sites. Arena rendering subtracts gaps and overlapping floor rectangles from that definition. Collision remains valid outside the currently streamed chunks; loading a new chunk cannot create or remove the bridge boundary. Movement, dodges and flight cannot escape the finite play area. No camera change is part of this map.

The architecture refinement derives closed exterior boundaries before streaming
clips them into chunks, so courts have open interiors and chunk joins create no
extra walls. All masonry is decorative and outboard of the existing floor.
Foreground coping is lower than the far wall to preserve combat visibility.
Stone, river and mist coordinates retain their logical origin across rebasing.
Enemy overhead bars and contact shadows now resolve the actual visible body,
including Causeway art; the hidden legacy sprite cannot suppress them.

| Discovery | Logical position | Run effect |
| --- | --- | --- |
| Memorial Brazier | (−18,432, +1,160) | Adds 0.3 seconds to Aeacus's recovery after an attack. |
| Memorial Brazier | (+4,608, −1,160) | Same benefit; stacks with the other braziers. |
| Memorial Brazier | (+19,968, +1,160) | Three lit braziers grant 0.9 seconds in total. |
| Sealed Funerary Alcove | (−12,288, −1,160) | Eight obols and eight raw experience, once. |
| Sealed Funerary Alcove | (+9,216, +1,160) | Same finite reward. |
| Sealed Funerary Alcove | (+16,896, −1,160) | Same finite reward. |
| Bell of the Silent Watch | (−6,144, 0) | Optional Gatebreaker Titan with three Oathbound Hoplites. Clear the court for 30 obols and 24 raw experience. |
| Shrine of the Crossroads | (−3,072, +440) | Existing shrine choice rules. |
| Shrine of the Crossroads | (+12,288, −440) | Existing shrine choice rules. |
| Ambrosial Spring | (+4,608, +1,080) | Existing choice of +1 Life regeneration per second or +20 Maximum Life for this run. |

The braziers do not heal, grant items or create additional power rewards. The alcoves and optional court do not award equipment or Power Scrolls. Ordinary defender death rewards remain subject to the game's existing enemy reward rules. The court follows the existing one-attempt trial rules: stay within 600 units, with eight seconds outside the court before abandonment. Leaving and returning after abandonment cannot restart or repay it.

Exactly three braziers, three alcoves, one optional court and two regular shrines are defined. New chunks do not generate additional discoveries. Stable logical chunk identities own their consumed/completed state; actor destruction, streaming and manual world rebasing do not restore rewards. A new run resets these records. The braziers' count is exposed to the boss recovery calculation through `GetCausewayBrazierCount()`; the alcove count and guardian completion are exposed to achievements.

Each new discovery uses measured Causeway prop art and the existing ground-shadow/lighting path. Memorial braziers start unlit; activation adds an animated spectral flame and a restrained blue light. The lit state returns when a consumed brazier streams back in. Earlier maps keep their existing site presentation.

## Power rewards and reachability

The two exploration Power Scrolls use the courts at X = ±7,680. Two Divine Sparks use the courts at X = ±13,824. The new Causeway Chalice is the Spark's vessel art; **Divine Spark** remains the collectible and currency name. The Spring is on the positive-side court at (+4,608, +1,080). Routes are calculated in logical bridge coordinates and converted to current local coordinates for actors and indicators.

Each Spark owns an independent reward ID, collection state, route and nearby actor. Its off-screen indicator has a separate negative marker ID and yellow outline. Either side can be collected first. Each collection grants one Spark, for two total; spending one does not remove the other pickup or erase collection progress. The Shores and Dunes retain one Spark each. Three committed upgrades are still required before a power may evolve, and each parent power still accepts only one Evolution.

All discoveries, both Scroll approaches, both Spark courts and the Spring have routes through the shared bridge definition. The route helper respects both signs of the longitudinal axis. It uses the center lane when a direct diagonal would cross a gap or miss a side court.

## Encounter schedule

The main crossing lasts 25 minutes, followed by a mandatory five-minute Last Passage. Aeacus arrives at **30:00**. This is thirty minutes before the boss fight, not a twenty-five-minute run or an optional overtime mode. Defeating Talos on the Ashen Dunes unlocks Chapter III.

| Time | Independent scheduled event |
| --- | --- |
| 1:00 | Two Funeral Processions begin at the opposite ends: 46 Hoplites per side, two rows of 23. |
| 2:30 | Oathbreaker Captain; guaranteed Power Scroll on defeat. |
| 7:00 | Funeral Charioteer; guaranteed Power Scroll on defeat. |
| 12:00 | Gorgon Oracle; guaranteed Power Scroll on defeat. |
| 17:00 | Cerberan Gatekeeper; guaranteed Power Scroll on defeat. |
| 20:00 | Condemned Host: Gorgon Seers, Phalanx Marshals and Grave Cantors join ordinary waves. |
| 22:00 | Additional Gorgon Oracle, without a Power Scroll. |
| 25:00 | Last Passage: Erinys Executioners, Gatebreaker Titans and Eclipse Hierophants enter the mix. |
| 27:00 | Additional Cerberan Gatekeeper, without a Power Scroll. |
| 30:00 | Aeacus arrives independently of all previous encounters and surviving enemies. |

Twelve-enemy companies add pressure at 6:00, 10:00, 15:00, 19:00, 22:00, 24:00, 26:00, 28:00 and 29:00. Each company has six Hoplites, four Arbalists and two support enemies appropriate to its stage. These arrivals begin beyond the visible play area and approach along the bridge. Each scheduled slot records delivery once; killing an actor never refills its slot. Failed placements retry independently without cancelling later events.

Ordinary pressure begins with one arrival per 0.9 seconds and grows to groups of six per 0.21 seconds, subject to the population cap and the selected difficulty's spawn-rate modifier. Chapter density increases from 1.0× to 1.8×, while its separate health multiplier rises from 1.45× to 2.2× across the run. Veteran and apex enemies supplement the core roster rather than replacing every ordinary enemy. Their mechanics and counterplay are documented in `CausewayCombat.md`.

Major enemies and finite formations use reserved population budgets. The final boss never requires a previous champion, formation or extra elite to die. Boss arrival reduces fresh ordinary reinforcements without deleting existing enemies, uncollected rewards or unresolved fights. The four designated champions and two starting Scrolls remain the only six acquisition opportunities. Weapons remain separate, and ordinary level-ups cannot acquire independent powers.

## World validation coverage

The focused native tests are:

- `ProjectRogue.Causeway.World.FiniteFloorLanesGapsAndObjectiveRoutes`: finite endpoints, three continuous lanes, real gaps, unique site identities and objective routes from both ends and spawn.
- `ProjectRogue.Causeway.World.StreamingCollisionRebaseAndMapIsolation`: production terrain selection, bounded 25-chunk streaming, component budgets, consistent collision, deterministic reconstruction, rebased site actors/markers and preserved Shores/Dunes branches.
- `ProjectRogue.Causeway.World.FiniteDiscoveryLedgerGuardianAndSpring`: one-time gifts, no added equipment or Scrolls, actual guardian kills, finite trial completion, rebase/revisit persistence and new-run reset.
- `ProjectRogue.Causeway.World.TwoIndependentChalicesStreamingRebaseAndPayment`: both collection orders, separate routes/markers, actor unloading, copied or stale callback rejection, two exact payments, unchanged eligibility, one Evolution per parent and single-reward behavior on earlier maps.

The October 1 integration compiled successfully with Unreal Engine 5.8.2. Build07 contains the final padded-frame art correction. The native evidence combines Native01, Regression01, Retry01 and ArtFinal01 under `Saved/Validation/MourningCauseway/Runs`. Retry01 passed all 26 focused tests with zero warnings, resolving the three initial failures; ArtFinal01 then passed all 18 Causeway tests after the final art correction.

The initial failures were test expectations: observing ring arrival after actors had already moved, expecting immunity during an independent contact attack, and expecting unloaded XP to merge without proving a clear route. The corrected tests preserve the full movement, combat and conservation checks. Original reports remain available. Logical floor and actor checks do not substitute for the separately recorded rendered review or a complete human playtest.

The final merged reports contain 137 distinct passing test identities. `Visual1600-03` and `Visual1920-02` each saved 25 actual-game captures with 198 fixture checks and zero failures. These cover all roster members in idle/warning/release poses plus objectives, terrain, processions and XP. The final review is `Saved/Validation/MourningCauseway/Final/Review.html`; it preserves earlier failed reports and links their focused passing reruns. No playable package was produced or published, and a complete thirty-minute human balance pass remains outstanding.

## Native experience workload comparison

`ProjectRogue.Causeway.Experience.NativeConsolidationWorkloadComparison` writes `Saved/Validation/MourningCauseway/XPComparison.json`. It supplies the same seeded positions and raw amounts for 1,000- and 10,000-drop cases, with a stationary hero and a 256-actor limit. A development-only switch disables compaction while leaving the current ledger, spatial index, actor pool and presentation paths identical. This is an approximation of unmerged workload cost, not a historical binary comparison.

The report separates spawn cost from 64 sampled presentation-refresh costs after asset priming and eight warmups. It records median/p95 refresh milliseconds, remaining ledger records, active and pooled actor counts, actual candidate checks and merges, and exact conservation of outstanding raw experience. Timings exclude the report's inspection work. It does not simulate pickup flights, run a renderer/GPU comparison, or establish gameplay frame rate. Desktop load is uncontrolled.

The completed Native01 comparison retained all 55,000 raw XP from 10,000 drops in both variants. With consolidation enabled, the record count fell to 256 and the full 256-actor field remained visible. Median/p95 refresh cost was 0.061/0.102 ms with consolidation, versus 1.657/2.868 ms without it. Total insertion cost for the entire 10,000-drop batch was 53.44 ms with merging; that added insertion work is reported separately rather than hidden by the steady-state improvement. This is a CPU ledger measurement, not an overall FPS claim. The raw report lives under the isolated Native01 User/Saved validation folder.
