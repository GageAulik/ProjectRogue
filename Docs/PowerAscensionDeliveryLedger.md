# Evolution delivery ledger

September 30, 2026 — 0.24.0 Unleashed implementation.

This ledger records the 44 general branches implemented in
`RoguePowerAscensionRuntime.cpp`. Moon Scythe and the six summon families own
physical actor implementations and are recorded in `EvolutionCompanionLedger.md`.
The complete branch index is `EvolutionUnleashedLedger.md`.

## Damage ownership

`D` is the current parent hit or pulse damage after its rank, rarity, attached
flat and percentage damage upgrades, specialization tradeoff and source-side
character scaling have been applied exactly once. It includes the current base
power strength pass. These are authored Styx coefficients, not borrowed source
game damage values or results of human balance testing.

Every separate attacking body or emission now owns its declared damage against
each enemy it actually touches. Twelve pillars do not divide a small sanctuary
budget; four overlapping flowers really deliver four attacks. A ring's twelve
rendered pieces still represent one swept ring, and a continuous beam still
hits an enemy once per emission. Independent later emissions can strike again.
Damage is never divided by target count or by the number of rendered particles.

Pillars of Judgment render as tall, ground-anchored gold-cracked monoliths,
reusing the existing measured 48-cell art. A holy ground seal marks each actual
impact footprint. The column appears when that phase damages enemies and then
settles through its authored cracked poses; linked follow-up impacts use a
smaller fragmented pose. Separate opacity limits keep the victim visible.
These presentation changes do not move damage earlier or later, add contacts,
or alter the judgment links. The former guardian-body placeholder is removed
from this branch; Athena's Procession retains its moving guardian silhouettes.
Spear Tribunal and Sentinels of Light similarly use the existing directional
Athena spear artwork for their independent thrusts, guarding blades and
launches. Their larger, narrow rendered canvases follow the existing attack
paths; neither their collision widths nor their damage amounts change.

Each committed cast stores its source damage, source identity, finite emission
list and per-emission hit sets. Lightning additionally reserves a finite
breadth-first frontier and one visited set per explicit wave. A child arc can
only deal damage after its departure enemy was hit by that wave. Later waves
are explicit authored attacks, not recursively triggered Echoes or item procs.

## General branch delivery

| Parent | Branch A | Branch B |
| --- | --- | --- |
| Thunderbolt | **Storm Sovereign:** `2 + Stormchain rank` branching waves; each opening hit is `2.2D`. Every generation retains that full damage. Each wave has fanout `2 + rank`, depth `3 + rank`, and up to `16 + 16×rank` reserved endpoints. Then `3 + 2×rank` seeking overloads at `1.6D` each. | **Thunderhead:** `6 + 2×rank` branching waves at `1.5D` per opening hit, each allowing `5 + 8×rank` endpoints with the same fanout/depth rules. Each wave adds a separately seeking `1.8D` discharge. Both branches keep useful repeated damage against a lone target. |
| Static Field | **Storm Cage:** three cages, each with three independently damaging `1.8D` rotating edges and three inward seeking `1.25D` node attacks. | **Ball Lightning:** three seeking `1.5D` cores, each with three independently damaging `.9D` satellites, then a seeking `2D` discharge. |
| Ion Sparks | **Living Lightning:** two branching networks; `1.5D` opening hits, `.88` retention per generation, fanout 2, depth 3 and 10 endpoints per network. Fork adds one fanout/depth and six endpoints. | **Storm Loom:** three such networks, plus an independent `1.25D` traveling surge to every reserved endpoint. The original critical-hit victim remains excluded when another enemy is available. With no alternate enemy, either branch concentrates its finite attacks on that original victim; this fallback cannot trigger Grounding. |
| Blood Nova | **Crimson Maelstrom:** three staggered crowns of six outward spirals at `1.6D` each, followed by a contracting `1.5D` ring. Crowns follow the player. | **Sanguine Spears:** eight seeking `1.8D` spears, prioritizing bleeding enemies and converging on remaining living enemies when fewer than eight are present. |
| Frost Nova | **Winter's Crown:** eight seeking `1.4D` lances, each followed by an independently aimed `1D` crystal impact. | **Glacial Rupture:** a larger `1.5D` frost front, followed by ten seeking `1.6D` crystal impacts. |
| Tidal Wave | **Poseidon's Charge:** three independent `1.8D` sea-horse paths, followed by a `1.6D` surf impact. | **Breaker of Shores:** advancing `2.2D` breaker and a separate wide `2.2D` collapse. |
| Undertow | **Sovereign Current:** five widening outward fronts at `1.1D` each, following the player. | **Abyssal Geysers:** eight seeking `1.4D` geysers, followed by a `1.8D` outward front. |
| Riptide | **Poseidon's Trident:** three independently damaging `1.8D` prongs and a `1.6D` convergence impact. | **Serpent Wake:** curved piercing passage `2.2D`, breach `2D`, then a seeking return pursuit at `1.8D`. |
| Retaliation | **Bronze Avenger:** enlarged `2D` guardian sweep, followed by a `2.5D` advancing strike. | **Spear Tribunal:** seven independently damaging, target-seeking `1.7D` spears. |
| Sacred Ground | **Athena's Procession:** twelve seeking guardian charges at `1.1D`, each followed by its own `.65D` sweep. | **Pillars of Judgment:** twelve target-seeking `1.25D` pillars, twelve linked `.8D` strikes and twelve seeking `.75D` follow-up impacts. A stationary isolated target can receive `33.6D`, instead of the old roughly `.375D` reachable share. Damage is never split among targets; protected healing is unchanged. |
| Divine Reprisal | **Sentinels of Light:** two harmless guarding blades followed by two independently seeking `2.5D` piercing launches. | **Prismatic Judgment:** two separate `1.8D` sacred bolts followed by two independent `2D` crossing barrages. |
| Funeral Rites | **Funeral Pyre:** three expanding soul waves at `1.8D` each. | **Dirge of the Fallen:** seeking `2D` procession, followed by a seeking `3D` impact. |
| Thornlash | **Hydra Vines:** every earned primary vine delivers an initial `2.4D` strike and two seeking `1.5D` bites. Earned heads converge against sparse targets instead of disappearing. | **Labyrinth of Thorns:** each earned vine delivers a `1.8D` linked strike and `1.8D` contraction. Extra vines remain useful against one enemy. |
| Bird Swarm | **Stymphalian Flight:** twelve independent piercing flights at `1.5D`, each continuing beyond its captured target and returning with a separate `.75D` attack. | **Murder of the Storm:** five curved `1.8D` flock sweeps, each followed by a damaging `.75D` return. |
| Stone Ward | **Titan's Boulder:** every earned stone periodically launches a seeking `2D` boulder and a seeking `1.2D` impact. | **Mountain's Embrace:** wider monolith contacts remain; each periodic eruption adds three outward `1.6D` fronts and a seeking `1.2D` impact per earned stone. |
| Ember Fan | **Breath of Typhon:** six seeking dragon streams at `1.1D` each; streams converge against a lone enemy. | **Phoenix Descent:** seeking `1.8D` flight, `2.5D` landing and three independent `.75D` fire eruptions. |
| Cinder Trail | **Road of Phlegethon:** full native trail damage remains. Each connected segment adds a `1.25D` traveling surge; a stationary single patch still adds its `1.25D` burst. | **Ashen Pursuers:** full native trail damage remains. Each emission releases four pursuers plus one per surviving patch up to four additional pursuers. Each deals `1.5D` independently and seeks a living enemy. |
| Fault Line | **Titan's Uprising:** six independent advancing `1.5D` uplifts, then a `2.2D` final uplift. | **Molten Divide:** four wide `1.4D` fissure pulses followed by a `2D` closing rupture. |
| Granite Ring | **Crown of the Mountain:** ten independently damaging `1.6D` rolling slabs, each followed by a seeking `1.2D` shard. | **Seismic Crucible:** expanding `1.8D` perimeter, contracting `2.2D` perimeter, then a large central `2D` eruption. |
| Pestilent Bloom | **Wandering Plague:** a moving `2D` grove pulse plus one seeking `1D` spore attack per phase. Movement advances at most 130 units between authored grove positions. | **Garden of Persephone:** four persistent connected flowers, each delivering `1.5D` independently per phase. Overlap adds real damage. Both branches retain a four-second attack lifetime; the normal half-second interval passes through the power's cadence calculation, adding phases as cadence improves. |
| Frozen Spikes | **Glacial Colonnade:** six independent `1.6D` pillars, each releasing an additional `1D` forward shard. | **Winter's Pursuit:** three advancing paths, each with six independent `1.25D` eruptions and a `2D` terminal cluster. The last eruption and terminal cluster reacquire living targets. |
| Searing Brand | **Typhon's Brand:** six seeking `1.1D` dragon streams using the already captured banked heat damage. | **Phoenix Seal:** `1.25D` initial seal, `1.8D` seeking flight, `2.5D` landing and three `.75D` fire eruptions. All attacks use captured heat. |

## Ordinary upgrade compatibility

Stable `PowerEvolution.*`, `PowerUpgrade.*`, `PowerMight.*`, `PowerReach.*` and
parent identities remain unchanged. Existing and later purchases flow through
these same calculations. Evolving preserves the six-power limit, acquired
upgrades, three-improvement eligibility and Divine Spark payment; the nine
Legendary-only parent deferrals remain unchanged.

- **Damage, rarity and specialization** affect the captured parent component
  once. Extra attacking bodies multiply delivery through actual new hit events,
  never by applying source bonuses repeatedly.
- **Cast cadence** enters the parent trigger/period and staged additional attack releases. Captured travel/pose durations retain their authored speed; Momentum remains a travel upgrade. Static's internal release
  spacing and Bloom's persistent pulse count also consume the current interval.
  Stone's secondary clock uses `2.8 / (orbit speed / 112.5)`; orbit speed already
  includes power tempo, so it is not applied a second time. Cinder emissions use
  the existing trail profile's damage interval. Both recurring clocks consume
  every earned interval, including multiple emissions in one frame, without
  discarding debt. Pending clocks preserve progress when cadence changes.
  Healing clocks stay separate.
- **Area/reach** affects collision widths, radii, target acquisition, ring reach
  and relevant travel destinations. Far Thunder also increases chain search
  distance; High Voltage still affects the captured Thunderbolt damage and
  chain search range. Crossfire retains its explicit 700-unit second-target
  search. Ice Advance enters the parent's committed eruption reach.
- **Momentum / growth speed** accelerates the relevant travel or growth clock.
  Early Blossom grows the actual grove and flower radius earlier. Lasting Embers
  retains patches, sustaining surges and additional pursuers; overlapping native
  patches still share their ordinary native damage interval.
- **Stormchain** grows branching fanout, generation depth, endpoint allowance,
  repeated waves and focused strikes. Conduction remains a conditional `.4D`
  discharge to at most three additional nearby enemies from an already
  electrified initial target. These secondary arcs cannot Echo.
- **Resonant Pulse** reserves every third core phase. Charged Perimeter remains
  conditional on cage edges or satellite attacks. **Grounding** still electrifies
  the original critical-hit victim only after a spark reaches another enemy;
  Fork extends actual network delivery. An evolved spark can instead concentrate
  on a lone critical-hit victim, without pretending Grounding reached another
  enemy. Ordinary unevolved sparks still require a different enemy.
- **Blood Price / Open Wounds** preserve their already-bleeding tests and the
  original capped healing callback. **Brittle / Brittle Ice / Flashover** inspect
  status before the new hit. **Crest / Deep Undertow / Crushing Pressure** retain
  source-specific vulnerability, pre-displacement range checks and protected
  enemies' displacement resistance; terrain still clips movement.
- **Twin Wake** remains two `.3D` secondary side waves. **Return Wave** adds a
  separate `.5D` return for every rolling slab or a `.5D` return perimeter.
  **Stone Resonance** keeps its outer-half condition.
- **Counterblast / Resolve / Consecration / Mercy / Mourning / Communion** retain
  defensive duration and protected healing behavior. Independent offensive
  emissions do not multiply once-per-cast healing callbacks or their caps.
- **Binding Light** retains its source-only vulnerability. **Branching Vines**
  adds at most two nonrecursive branches per primary endpoint at 40% of the
  branch's opening strike damage. Primary victims are reserved first; branch
  attacks cannot Echo. **Hooked Barbs** uses actual hit damage.
- **Harrier Flight / Clipping Wings** keep their original parent pulse condition,
  one-second slow, resistance and source-only vulnerability. **Living Stone /
  Stone Orbit / Charged Impact / Stone Shards** retain intact clockwise contact
  simulation, every earned stone and no per-target contact cooldown.
- **Banked Heat / Clinging Ash / Lasting Embers** retain shared native trail
  exposure and one-second slow. **Contagion / Wither / Early Blossom** inspect
  living transformed footprints. Decay spreading keeps its shared one-second
  cooldown, three-target limit and strongest-status refresh behavior.
- **Gathering Heat / Lingering Brand / Kindled Burst** retain captured heat,
  original Burn duration and the conditional secondary `.35D` burst. Secondary
  Brand bursts cannot apply status, Echo or trigger another Brand.

Named Echoes capture eligible transformed root hits at impact, with existing
named delays. Universal Power Echo yields to a named repeat. All Echoes remain
one generation, damage-only and nonrecursive; neither Echoes nor item procs
construct new Evolution networks. Pause, reset, world offset and VFX cleanup
remain owned by gameplay clocks and committed cast state.

## Presentation and verification boundary

General transformed effect canvases now reach 280 world units where appropriate,
with larger widths tied to real collision footprints and independent authored
pose clocks. Coarse source sampling and atlas content are unchanged. Pillar and
other grounded impacts stay on the ground after damage; traveling forms retain
real paths and flight height. This is a reuse and combat-motion pass, not approval
or completion of the planned illustrated art overhaul.

`ProjectRogue.Evolution.CommittedTransformations` still covers all 44 branches,
source attribution, pause/rebase/reset, named Echo non-recursion and reduced
VFX parity. Its obsolete shared-budget assertions have been replaced with
independent-attack assertions.

`ProjectRogue.Evolution.UnleashedAttackOwnershipAndScaling` adds all 44 branches
against a lone enemy, moving boss and crowd; writes
`Saved/AscensionUnleashedMetrics.csv`; checks Pillars' exact `33.6D` isolated
accounting and crowd-density parity; checks both Thunderbolt branches with
Stormchain ranks 0–3 against isolated and crowded targets; and checks finite
termination, Mercy's healing protection, and both Ion branches through the
real critical-hit trigger with and without another enemy.

These fixtures have been authored, not declared passed merely because they
exist. Record actual engine results and normal-zoom captures in the release
validation record. Direct cast fixtures do not establish normal trigger rates,
end-to-end DPS, human balance, or production performance with six heavily
upgraded simultaneous powers. Effects-strength parity remains mandatory.
