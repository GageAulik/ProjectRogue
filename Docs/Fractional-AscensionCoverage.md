# Fractional Ascension damage coverage

Implementation baseline: October 6, 2026. This document describes source changes;
it is not a claim that a new playable package has been produced or playtested.
Validation results belong in the accompanying balance report.

## Damage contract

`RogueAscensionDamage::FromParent` converts one corresponding fully scaled
unevolved hit, tick, or summon strike to **10%**. This is a per-event coefficient,
not a cast-wide budget, victim-count divisor, upgrade-count multiplier, or
recursive reduction. More attacks can still produce more total damage.

Parent ranks, rarity, ordinary damage upgrades, equipment and applicable owner
stats remain effective. Ordinary conditional damage, target defenses and type
bonuses are resolved once through their normal paths. New casts/attacks capture
the current parent value; an already committed summon attack retains its damage
and independent status snapshot when its source request refreshes.

`RoguePowerAscensionRuntime.cpp` converts shared runtime casts. Moon Scythe
converts its ordinary profile in `RogueProjectile.cpp` before any transformed
flight phase. `RogueSummonAscension.cpp` converts one ordinary summon strike
after its ordinary conditional modifiers. Stone Ward's transformed monolith
contact path applies the same contract in `RoguePanPowers.cpp`.

The coefficient is internal. The selected Evolution's player-facing description
explains its attacks. Current/next numerical parent summaries are explicitly
labeled **Base power reference (before Evolution)**, rather than representing
unevolved damage as an evolved hit or total volley.

## Complete catalog: 29 parents, 58 branches

Each row covers both named branches and every damaging phase they create.

| Parent / stable ID | Branches | Corresponding parent component and transformed coverage |
|---|---|---|
| Thunderbolt | Storm Sovereign; Thunderhead | One parent lightning strike: branching hits, overloads, storm waves and discharges. |
| Static Field / `StaticField` | Storm Cage; Ball Lightning | One parent pulse: cages, edges, seeking nodes, cores, satellites and final discharge. Old pulse damage decay is removed. |
| Ion Sparks / `IonSparks` | Living Lightning; Storm Loom | One parent spark derived from the triggering critical hit: every network strike and subsequent surge. |
| Blood Nova / `BloodNova` | Crimson Maelstrom; Sanguine Spears | One parent nova hit: crown phases, collapse and spear waves. Parent Bleed is an independent component. |
| Frost Nova / `FrostNova` | Winter's Crown; Glacial Rupture | One parent frost hit: lance, crystal, front and eruption phases. |
| Tidal Wave / `TidalWave` | Poseidon's Charge; Breaker of Shores | One parent wave hit: charge contacts, surf impacts, advancing waves and later crashes. |
| Undertow | Sovereign Current; Abyssal Geysers | One parent pulse: outward currents, geysers and final front. Displacement remains separate from damage. |
| Riptide | Poseidon's Trident; Serpent Wake | One parent water-lance hit: prongs, convergence, serpent contacts, breach and pursuit. |
| Retaliation | Bronze Avenger; Spear Tribunal | One parent retaliatory strike: guardian sweep, advancing strike and spectral spears. |
| Sacred Ground / `SacredGround` | Athena's Procession; Pillars of Judgment | One parent pulse's per-recipient damage: guardian contacts/sweeps, pillar impacts, links and second impacts. The unevolved pulse already divides its damage among nearby eligible enemies; capture that parent component once. Do not divide again among transformed pieces or their victims. Healing is independent. |
| Divine Reprisal / `DivineReprisal` | Sentinels of Light; Prismatic Judgment | One parent sacred-bolt hit: blade contacts, launches, impact points and crossing barrages. |
| Asphodel Legion / `AsphodelLegion` | Phalanx of the Dead; Myrmidon Charge | One warrior strike: spear thrusts, charge contacts, spectral allies and landing sweep. |
| Shades of Styx / `ShadesOfStyx` | Choir of Lament; Soul Weavers | One shade attack: spectral waves, tether pulses and eruptions. Curse and slow behavior remain ordinary effects. |
| Ossuary Archers / `OssuaryArchers` | Bone Ballistae; Rain of the Ossuary | One archer arrow: piercing bolts, terminal impacts and arrow landing bursts. |
| Grave Captain / `GraveCaptain` | Colossus of the Grave; Standard of the Fallen | One captain strike: melee, sweep, slam, shockwave and spectral warrior contacts. |
| Soul Harvest / `SoulHarvest` | Ferryman's Passage; Reaping Host | One harvested spirit strike: skiff/reaper contacts and each scythe pass. Recruitment and lifetime remain independent. |
| Funeral Rites / `FuneralRites` | Funeral Pyre; Dirge of the Fallen | One qualifying parent death-triggered burst: expanding waves, procession contacts and final detonation. These attacks cannot recursively recruit new pyres. |
| Alpha / `AlphaPack` | Hounds of Hades; Moon Hunt | One wolf bite: transformed pounces, sweeping bites, spectral hounds and landings. Moon Hunt retains two ordinary bites before the transformed third attack. |
| Thornlash | Hydra Vines; Labyrinth of Thorns | One parent vine strike: opening, repeated bites, network and contraction. Learned secondary branches retain their ordinary damage relationship. |
| Bird Swarm / `BirdSwarm` | Stymphalian Flight; Murder of the Storm | One parent damage tick: each outgoing bird/flock contact and each permitted return contact. The 10% amount is not divided among birds or victims. |
| Stone Ward / `StoneWard` | Titan's Boulder; Mountain's Embrace | One parent stone contact: boulders, terminal impacts, transformed monolith contacts, shockwaves and eruptions. Titan's Boulder retains ordinary orbiting-stone contacts. |
| Ember Fan / `EmberFan` | Breath of Typhon; Phoenix Descent | One parent fire-front hit: streams, dives, landings and eruptions. Parent Burning is an independent component. |
| Cinder Trail / `CinderTrail` | Road of Phlegethon; Ashen Pursuers | One parent trail tick: added flame surges and pursuer attacks. Both branches retain the ordinary damaging trail and its original Burning. |
| Fault Line / `FaultLine` | Titan's Uprising; Molten Divide | One parent fissure hit: advancing eruptions, uplift, cleft pulses and closure. Molten appearance does not add Burning. |
| Granite Ring / `GraniteRing` | Crown of the Mountain; Seismic Crucible | One parent ring hit: slabs, shards, outward phase, collapse and central eruption. Learned Return Wave retains its ordinary half-damage relationship. |
| Moon Scythe / `MoonScythe` | Harvest Orbit; Selene's Descent | One parent crescent contact: transformed outbound/orbit/descent and landing. Learned Return Flight retains half of that converted crescent's damage. |
| Pestilent Bloom / `PestilentBloom` | Wandering Plague; Garden of Persephone | One parent bloom pulse: grove pulses, spores and flower pulses. Parent Decay is an independent component. |
| Frozen Spikes / `FrozenSpikes` | Glacial Colonnade; Winter's Pursuit | One parent eruption hit: pillars, shards, advancing eruptions and crystal clusters. |
| Searing Brand / `SearingBrand` | Typhon's Brand; Phoenix Seal | One corresponding parent Brand strike, with captured banked heat once: streams, seals, phoenix contacts, landing and eruptions. Parent Burning is independent. |

## Retained ordinary components and relationships

- **Cinder Trail, both branches:** ordinary trail contact and Burning remain at
  their ordinary strength. Newly created surges/pursuers use the fractional rule.
- **Titan's Boulder:** ordinary orbiting stones retain ordinary contact damage;
  launched boulders and their impacts are fractional. Mountain's Embrace changes
  the orbiting contacts themselves, so its monolith contacts are fractional too.
- **Moon Hunt:** its first two wolf attacks remain ordinary bites. Its third
  attack is the transformed rush and all rush phases are fractional.
- **Moon Scythe:** neither evolved branch retains a separate full-strength
  outbound hit. Lunar Volley's ordinary 70% per-crescent profile applies before
  conversion. Return Flight deals half the converted root, never half the former
  amplified landing. Selene's descent, landing and return consequently reference
  one parent crescent at 0.10, 0.10 and 0.05 respectively.
- **Ordinary conditional upgrades:** examples include Commanding Blow, Last
  Stand, Shield Wall, Pack Tactics, Brittle, Pressure and Banked Heat. Their
  existing conditions still apply; they are not new Ascension multipliers.
- **Ordinary subordinate attacks:** Thunderbolt's Conduction arcs retain 40%,
  Thornlash's learned branches 40%, Searing Brand's Flashover 35%, Granite Ring's
  Return Wave 50%, and learned summon Cleave 90% of the corresponding converted
  component. These fractions belong to ordinary upgrades, not authored Evolution
  phase budgets.
- **Echoes:** ordinary Echo damage relationships apply to already converted
  packets. They do not receive a second 10% conversion and cannot recursively
  produce further Echoes, casts or independent status applications.

## Independent status channels

Blood Nova's Bleed, Ember Fan/Cinder Trail/Searing Brand Burning, Pestilent Bloom
Decay and a summon's independently supplied `StatusPayload.DPS` convert once from
their own parent damage rate. Their duration, application chance and control
strength are not damage coefficients.

Bleed derived directly from an already converted hit (Thornlash Barbs, Soul Rend
and Barbed Arrows) retains its ordinary fraction of that hit and does not convert
again. Ordinary stronger-status refresh rules remain intact. Damage-type bonuses
and enemy defenses stay in the common damage/status resolution paths.

## Focused evidence

`ProjectRogue.Evolutions.MoonAndCompanionFormsRuntime` exercises all twelve summon
branches using actual source-attributed health damage and hit counts. It also
checks independent Burning, derived Bleed, damage-only Echoes, conditional
Commanding Blow, retained ordinary Moon Hunt bites, and all 58 branches' owned
tooltip/current-next reference labeling.

`ProjectRogue.Evolutions.SeekingMoonAndCompanionInheritance` checks real Moon
targeting, finite returns, the exact descent/landing/return relationship,
frame-partition invariance and source refresh. A committed summon attack retains
its damage while the following attack inherits the upgraded parent.

These are test coverage descriptions, not test-result claims. The root validation
report records compilation, execution results and comparative crowd measurements.
