# Evolution delivery ledger

This ledger describes the committed combat geometry in
`RoguePowerAscensionRuntime.cpp`. It covers the 44 non-companion/non-Moon
branches. The six summon families and Moon Scythe retain their own physical
actor implementations in `RogueSummonAscension.cpp` and
`RogueMoonAscension.cpp`.

These are **Styx-authored coefficients**, not damage values taken from Halls
of Torment. `D` means the current parent's existing root hit or pulse damage,
including its rank, rarity, attached damage upgrades, specialization tradeoff
and source-side character scaling exactly once. The existing parent cooldown
or weapon-hit trigger starts each transformed cast. Area and travel-speed
investments continue to affect the relevant geometry and travel clocks.

Targets receive each declared phase once, regardless of frame rate or the
number of overlapping visual parts. Different phases intentionally can hit
again. Damage remains independent of the VFX pool and effects setting. An
individual branch's total crowd damage depends on coverage; the table is not
a promise of single-target DPS or a claim of finished human balance testing.

| Parent | Branch A delivery | Branch B delivery |
| --- | --- | --- |
| Thunderbolt | Up to 12 distinct linked enemies, plus Stormchain ranks; first `D`, subsequent `.65D` adjusted by existing chain retention rarity. Connections release 0.075s apart. | Six walking storm bolts plus Stormchain ranks, `.35D` each at 0.25s spacing, then `.65D` local discharge. Each bolt starts at the preceding captured endpoint and excludes that departure enemy. |
| Static Field | Three moving triangular cages; three links share each phase's target set. Each phase hits a target once for `1.15D`, starting 0 / 0.9 / 1.8s. | Three pursuing core paths at `.65D`; each emits three `.2D` satellite paths. Final `.6D` discharge. Core speed changes travel. |
| Ion Sparks | Eight distinct links: first `D`, remaining `.65D`; Fork adds one further enemy at `.5D`. | Six target connections, a `.6D` linked strike and `.8D` traveling surge. Fork adds a seventh connection at half those amounts. |
| Blood Nova | Six expanding spirals share one `1.25D` hit per target over 0.95s. | Eight blood spears prioritize bleeding enemies, share one `1.35D` hit per target. |
| Frost Nova | Eight traveling lances share one `D` phase; their crystal impacts share one `.45D` phase. | Expanding `.7D` frost front, followed by `.75D` coordinated crystal impacts. |
| Tidal Wave | Three parallel sea-horse paths share one `D` phase, followed by `.4D` ending surf. | Traveling `.75D` breaker, followed by an arcing `.75D` collapse beyond its first endpoint. |
| Undertow | Three outward traveling fronts, `.45D` per front, following the moving player. | Six geysers share a `.75D` phase, followed by a `.6D` outward front. |
| Riptide | Three diverging and reconverging paths share `D`, then a `.4D` endpoint impact. | Curved water-serpent passage `.8D`, followed by `.7D` breach. |
| Retaliation | Guardian sweep `.65D`, followed by forward `.85D` strike. | Seven staggered spear paths share one `1.4D` phase. |
| Sacred Ground | Three beats of four moving guardians. Each emission owns `.125D` **shared among its actual targets**: total budget `1.5D`. | Three beats of four pillars with the same twelve `.125D` shared budgets. |
| Divine Reprisal | Two harmless orbiting guard blades, then two independently aimed `1.25D` launches. | Two `.65D` bolts establish separate `.75D` crossing lanes at captured enemy impact positions. |
| Funeral Rites | Three outward spectral waves at `.55D` each. | Traveling procession `.65D`, then `.9D` funeral impact. |
| Thornlash | One Hydra head per existing primary vine; `1.2D` primary paths. | Connected vine paths `.75D`, then contracting paths `.65D`. |
| Bird Swarm | Eight piercing flights continue beyond their captured targets by 85% of the current range and share one `1.2D` phase; visible harmless return flights re-form around the moving player. | Three curved flock sweeps share one `1.4D` phase, followed by visible harmless return flights. |
| Stone Ward | Existing intact orbit and contacts remain. Every `2.8s / orbit-speed ratio`, each earned stone launches a separate rolling `.6D` boulder. | Existing stones become monoliths with 60% wider contact radius and visible contact impacts. A `.35D` outward stone front occurs on the same 2.8s orbit-scaled clock. |
| Ember Fan | Six sweeping dragon streams, `.25D` each over a finite attack window. | Phoenix passage `.6D`, then `.85D` landing on captured ground within the forward enemy group. |
| Cinder Trail | Native shared trail tick retains `.5D`; a traveling flame surge along connected patches supplies another `.5D` per target. A stationary single patch retains both halves. | Native shared tick retains `.5D`; up to four distinct ember pursuers share one additional `.5D` phase. |
| Fault Line | Six advancing uplifts share `D`; final large uplift `.6D`. | Four timed fissure pulses at `.35D` each, then `.4D` closing rupture. |
| Granite Ring | Ten outward rolling slabs share `1.25D`. | Expanding `.5D` perimeter, contracting `.8D` perimeter, central `.5D` impact. |
| Pestilent Bloom | Eight half-second moving-grove phases at `1.15D`, preserving early growth. The rooted grove advances at most 55 units between each phase. | Four connected flower positions share each of eight `1.1D` phases. Overlapping flowers never multiply a target's damage within that phase. |
| Frozen Spikes | Six pillars share `D`, with forward shards sharing an additional `.35D` phase. | Three independently aimed eruption paths share `.9D`; endpoint clusters share `.55D`. |
| Searing Brand | Six finite dragon streams at `.25D`, using the captured banked-heat damage. | `.25D` initial seal shares its first hit set with a `.6D` phoenix passage; separate `.85D` final detonation. |

## Upgrade compatibility

Every existing ordinary upgrade retains its identity. New `PowerAscension.*`
records do not replace or rename saved `PowerEvolution.*` records.

- Damage, area, reach, cast cadence and delivery speed flow from the existing
  parent's calculation. Triggered Ion Sparks, Riptide, Divine Reprisal and
  Searing Brand keep their existing critical-hit or attack-count triggers.
- **Stormchain / High Voltage** retain their source formulas; Stormchain extends
  the network or the number of walking bolts. Conduction remains one `.4D`
  discharge to at most three additional enemies within 140 units of an
  electrified initial target. Its secondary paths cannot Echo.
- **Resonant Pulse** reserves every third core phase, not every third complete
  transformed cast. Charged Perimeter applies at cage edges or satellite
  discharges; it does not become an unconditional bonus to the core.
- **Grounding** electrifies the original struck enemy when a committed spark
  reaches another target. The original departure enemy is excluded from network damage and other endpoints are not electrified by Grounding. Fork adds one weaker connection.
- **Blood Price / Open Wounds** retain their already-bleeding conditions and
  the original shared healing cooldown and cap.
- **Brittle / Brittle Ice / Flashover** still inspect the target's status before
  applying the new hit. They are not unconditional Evolution multipliers.
- **Crest / Deep Undertow / Crushing Pressure** retain outward movement,
  source-only vulnerability and pre-displacement range checks. Major enemies
  and intact shield formations resist displacement; terrain still clips it.
- **Twin Wake** remains its two `.3D` secondary side waves. Return Wave remains
  a distinct `.5D` return pass for either Granite Ring branch. Outer-half Stone
  Resonance remains conditional.
- **Counterblast / Resolve / Consecration / Mercy / Mourning / Communion** keep
  their original source identity, defensive duration or healing cooldown.
  Multi-part art never multiplies the once-per-cast healing callback.
- **Binding Light / Crossfire** apply to evolved sacred bolts and their
  coordinated follow-up. Binding retains its source-only vulnerability; Crossfire keeps its fixed 700 targeting range.
- **Branching Vines** adds at most two weaker `.4D` branches per existing primary
  endpoint, with no recursive branches. Primary targets are reserved first.
  Hooked Barbs uses the actual hit's damage, so weaker branches retain weaker
  bleeding. Those branches do not Echo. Actor-bound vine art uses actual
  player/chain-source and enemy endpoints.
- **Harrier Flight** still enhances every third Bird Swarm pulse. Clipping Wings
  keeps its one-second slow, resistance and source-only vulnerability.
- **Living Stone / Stone Orbit / Charged Impact / Stone Shards** retain the
  original clockwise contact simulation. Evolutions add no contact cooldown,
  target cap, shared summon cap, or lost earned stone. The normal 2/4/6 stones
  and Wild Concord's extra stone remain.
- **Banked Heat / Clinging Ash / Lasting Embers** retain shared patch exposure,
  duration and cadence. Clinging Ash keeps its one-second slow. Half of a Cinder Trail tick moves to the transformed
  emission; overlapping native patches still do not multiply damage.
- **Contagion / Wither / Early Blossom** inspect the living transformed
  footprints. Decay spreading retains the single shared one-second cooldown,
  three-target limit and strongest-status refresh rule. Rootgarden flower footprints persist between damage ticks, and Wither keeps its one-second slow.
- **Gathering Heat / Lingering Brand / Kindled Burst** use Searing Brand's
  already-captured heat damage and original Burn duration. An already-burning
  initial target still adds the secondary `.35D` burst; the burst cannot
  reapply statuses, Echo or trigger another Brand.

Named Echo upgrades capture each transformed root hit at its impact time and
retain the existing delay: Storm Memory 0.45s, Resonant Pulse 0.6s, Cold Snap
0.65s, Ebb 0.7s, Receding Water 0.6s, Counterblast 0.5s, Consecration 0.8s,
Mourning 0.7s, Backdraft 0.35s, Aftershock 0.5s and Second Eruption 0.4s.
Captured damage is grouped per source/time to avoid one event per particle.
Echoes remain damage-only, hit the captured surviving enemies, and never
recast the Evolution. Universal Power Echo yields to a named repeat.

## Verification boundary

`ProjectRogue.Evolution.CommittedTransformations` exercises all 44 branches
against the same 36-enemy fixture using a captured 100-damage component. Its
machine-readable output is `Saved/AscensionDeliveryMetrics.csv`. It also checks
source attribution, no free healing, paused clocks, world rebasing, reset,
sanctuary's shared budget and a named Echo's non-recursion. Focused compatibility cases cover slow durations, Grounding target identity, Crossfire range and continuous Rootgarden footprints. A representative parity fixture compares both branches of Thunderbolt, Thornlash, Pestilent Bloom and Stone Ward at effects strength 0 / 0.2 / 1 without changing player settings.

Those metrics establish that the distinct paths deal real damage without a
renderer driving the simulation. They are not a substitute for normal-zoom
clips, representative upgrade combinations, boss resistance checks, production
performance measurements or human balance testing. Record completed runs and
their outcomes in the release validation record rather than treating the
existence of this test as a passing result.
