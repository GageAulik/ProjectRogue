# Unleashed: all 58 Evolution branches

September 30, 2026. This index records implemented branch identities and combat
roles for the 0.24.0 overhaul. It replaces the earlier expectation that a general
Evolution should fit a small shared 1.2–1.8D phase allowance.

The 44 general branches are implemented in `RoguePowerAscensionRuntime.cpp`;
[their delivery ledger](PowerAscensionDeliveryLedger.md) records exact attacks,
damage factors, target acquisition, protected callbacks and ordinary-upgrade
compatibility. The remaining 14 use Moon and summon actors;
[their companion ledger](EvolutionCompanionLedger.md) records each projectile,
head, escort, thrust, pulse and impact separately.

This is an implementation index, not a declaration that engine tests, normal
zoom clips or human balance review passed. Verification outcomes belong in the
release validation report. The tests below are explicit execution entry points.

## Shared acceptance contract

- All 58 stable branch IDs and all parent/upgrade IDs remain intact. Ordinary
  upgrades still apply before or after evolving. The six-power limit, three
  committed improvements, Divine Spark payment and nine Legendary-only parent
  deferrals are unchanged.
- Additional attacking bodies deliver additional real damage. Per-emission hit
  sets prevent frame overlap from generating extra hits; explicit separate
  emissions can hit the same enemy. Visual pool limits and effects strength do
  not decide damage, targeting, cadence or status delivery.
- Source damage is captured once. One-generation Echoes and secondary attacks
  cannot recursively create Evolutions, healing, item triggers or new Echoes.
  Protected healing cooldowns and caps remain separate from offensive cadence.
- Damage, attack cadence, area, range, duration, growth/travel speed and earned
  counts flow through their applicable source calculations. Persistent
  offensive clocks consume all earned intervals. New purchases preserve pending
  source-clock progress. Captured motion remains governed by its actual path.
- Existing art is enlarged and animated through authored poses and real motion;
  effective sampling stays coarse. This does not replace or imply approval of
  the planned illustrated art overhaul in `ArtDirection.md`.

## General delivery branches — 44

| Stable branch ID | Name | Transformed combat role |
| --- | --- | --- |
| `PowerAscension.Thunderbolt.StormSovereign` | Storm Sovereign | Unleash branching lightning through several generations of enemies, followed by seeking overload strikes. Stormchain adds branches, generations and repeated attacks, including against a lone enemy. |
| `PowerAscension.Thunderbolt.Thunderhead` | Thunderhead | Raise a pursuing storm that repeatedly branches between enemies and strikes its victims with concentrated discharges. Stormchain adds more waves and larger branching networks. |
| `PowerAscension.StaticField.StormCage` | Storm Cage | Three storm cages form around enemy groups. Each rotating edge attacks independently while its nodes fire seeking lightning inward. |
| `PowerAscension.StaticField.BallLightning` | Ball Lightning | Three pursuing lightning cores each release three independently damaging satellites, followed by a large seeking discharge. |
| `PowerAscension.IonSparks.LivingLightning` | Living Lightning | Critical basic attacks release two branching lightning networks. Fork expands every network. When no other enemy is nearby, the lightning concentrates on the original victim. |
| `PowerAscension.IonSparks.StormLoom` | Storm Loom | Critical basic attacks weave three branching networks and send a separate surge to every linked enemy. Fork expands the networks; a lone victim receives concentrated repeated strikes. |
| `PowerAscension.BloodNova.CrimsonMaelstrom` | Crimson Maelstrom | Three crowns of six blood crescents spiral outward around you, then collapse in a final wave. Each crescent strikes and bleeds enemies along its path. |
| `PowerAscension.BloodNova.SanguineSpears` | Sanguine Spears | Launch eight seeking blood spears, prioritizing bleeding enemies. Each spear deals its own damage; remaining spears converge when fewer enemies remain. |
| `PowerAscension.FrostNova.WintersCrown` | Winter's Crown | Launch eight seeking ice lances. Every lance erupts into its own damaging crystal formation at a living enemy. |
| `PowerAscension.FrostNova.GlacialRupture` | Glacial Rupture | An enlarged frost front sweeps outward, followed by ten individually damaging crystal eruptions that seek living enemies. |
| `PowerAscension.TidalWave.PoseidonsCharge` | Poseidon's Charge | Three spectral sea horses charge across separate lanes. Each deals full charge damage before a powerful crashing surf impact. |
| `PowerAscension.TidalWave.BreakerOfShores` | Breaker of Shores | A deep wave advances through enemies, curls upward, then delivers a second powerful crash across a wider area. |
| `PowerAscension.Undertow.SovereignCurrent` | Sovereign Current | Five increasingly wide outward currents sweep around you, each delivering its own damaging surge. Protected enemies resist displacement. |
| `PowerAscension.Undertow.AbyssalGeysers` | Abyssal Geysers | Eight seeking water eruptions strike independently before a final outward front. Ordinary enemies are pushed away from you. |
| `PowerAscension.Riptide.PoseidonsTrident` | Poseidon's Trident | Every fifth basic attack releases three independently damaging water prongs that diverge and reconverge in a powerful distant impact. |
| `PowerAscension.Riptide.SerpentWake` | Serpent Wake | Every fifth basic attack releases a piercing water serpent that breaches in a powerful splash, then pursues a living enemy for another strike. |
| `PowerAscension.Retaliation.BronzeAvenger` | Bronze Avenger | Losing Life manifests a large spectral guardian that sweeps nearby enemies, then delivers a powerful advancing strike. |
| `PowerAscension.Retaliation.SpearTribunal` | Spear Tribunal | Losing Life raises seven seeking spectral spears. Each thrust deals its own damage, converging on remaining enemies when the crowd thins. |
| `PowerAscension.SacredGround.AthenasProcession` | Athena's Procession | Twelve spectral guardians charge toward living enemies in three waves. Each charge ends in its own damaging sweep. Healing keeps its separate cooldown and limit. |
| `PowerAscension.SacredGround.PillarsOfJudgment` | Pillars of Judgment | Twelve pillars seek living enemies. Each deals a full strike, links to another victim and triggers a second impact. A lone enemy can receive the entire barrage. Healing is unchanged. |
| `PowerAscension.DivineReprisal.SentinelsOfLight` | Sentinels of Light | Every fourth basic attack forms two spectral blades that guard your perimeter, then independently pursue enemies with powerful piercing launches. |
| `PowerAscension.DivineReprisal.PrismaticJudgment` | Prismatic Judgment | Two powerful sacred bolts establish separate impact points. Each point releases its own crossing barrage through the enemy group. |
| `PowerAscension.FuneralRites.FuneralPyre` | Funeral Pyre | A qualifying summon kill raises a spectral pyre that releases three powerful expanding soul waves. These attacks cannot trigger more pyres. |
| `PowerAscension.FuneralRites.DirgeOfTheFallen` | Dirge of the Fallen | A qualifying summon kill releases a seeking spectral procession that pierces enemies and erupts in a large funeral detonation. |
| `PowerAscension.Thornlash.HydraVines` | Hydra Vines | Each earned vine becomes a seeking Hydra head that strikes three times. Learned branches grow from primary victims into new enemies at 40% of the opening strike damage. |
| `PowerAscension.Thornlash.LabyrinthOfThorns` | Labyrinth of Thorns | Every earned vine connects a living enemy into a damaging network, then contracts for another independent cutting strike. Extra vines converge when fewer enemies remain. |
| `PowerAscension.BirdSwarm.StymphalianFlight` | Stymphalian Flight | Twelve birds launch at enemies, pierce beyond them and cut through the crowd again while returning to your flock. Every bird deals its own damage. |
| `PowerAscension.BirdSwarm.MurderOfTheStorm` | Murder of the Storm | Five large flocks sweep along curved paths through enemies, then deal another attack on their return. Each flock owns its own strikes. |
| `PowerAscension.StoneWard.TitansBoulder` | Titan's Boulder | Every intact orbiting stone periodically launches a seeking boulder that pierces enemies and ends in a powerful impact. Orbit speed accelerates these volleys. |
| `PowerAscension.StoneWard.MountainsEmbrace` | Mountain's Embrace | Your orbiting stones become heavy monoliths with wider contact attacks. Three outward shockwaves and one seeking impact per stone accompany each periodic eruption. |
| `PowerAscension.EmberFan.BreathOfTyphon` | Breath of Typhon | A large dragon releases six independently damaging fire streams, sweeping between living enemies. A lone enemy can receive every stream. |
| `PowerAscension.EmberFan.PhoenixDescent` | Phoenix Descent | A phoenix pursues enemies, dives into a powerful landing and delivers three further fire eruptions. Every phase deals its own damage. |
| `PowerAscension.CinderTrail.RoadOfPhlegethon` | Road of Phlegethon | Your full-strength burning trail becomes a molten river. Connected patches launch additional independently damaging flame surges along the path. |
| `PowerAscension.CinderTrail.AshenPursuers` | Ashen Pursuers | Your full-strength burning trail releases seeking ember creatures. More surviving patches add pursuers; each creature delivers its own attack. |
| `PowerAscension.FaultLine.TitansUprising` | Titan's Uprising | Six advancing stone eruptions each deal their own damage before a massive final uplift. Enemies caught by successive eruptions are struck again. |
| `PowerAscension.FaultLine.MoltenDivide` | Molten Divide | A wide cleft delivers four powerful Earth-damage pulses, then closes in a final rupture. It does not apply Burning. |
| `PowerAscension.GraniteRing.CrownOfTheMountain` | Crown of the Mountain | Ten independently damaging stone slabs roll outward, then release seeking shards. Learned Return Wave adds a separate return attack for every slab. |
| `PowerAscension.GraniteRing.SeismicCrucible` | Seismic Crucible | A wide stone perimeter strikes outward, collapses inward and ends in a large central eruption. Each phase delivers a powerful separate attack. |
| `PowerAscension.PestilentBloom.WanderingPlague` | Wandering Plague | A pursuing grove advances through enemy groups while sending seeking spore attacks. Faster attacks add more pulses during its lifetime; Early Blossom grows its reach sooner. |
| `PowerAscension.PestilentBloom.GardenOfPersephone` | Garden of Persephone | Four connected flowers attack independently throughout their lifetime. Overlapping flowers deal additional damage; faster attacks add more pulses and Early Blossom grows their reach sooner. |
| `PowerAscension.FrozenSpikes.GlacialColonnade` | Glacial Colonnade | Six large ice pillars advance along a lane. Each pillar deals its own impact and releases a separate damaging shard. |
| `PowerAscension.FrozenSpikes.WintersPursuit` | Winter's Pursuit | Three ice fronts advance toward separate enemy positions. Every eruption deals its own damage before the fronts finish in powerful crystal clusters. |
| `PowerAscension.SearingBrand.TyphonsBrand` | Typhon's Brand | An eligible critical basic attack releases six seeking dragon streams, each carrying the captured banked heat. These streams cannot create new Brands. |
| `PowerAscension.SearingBrand.PhoenixSeal` | Phoenix Seal | An eligible critical basic attack places a powerful seal, releases a seeking phoenix and triggers a landing followed by three fire eruptions. Every attack retains captured banked heat. |

## Moon and companion branches — 14

Every learned crescent or earned companion retains its independently damaging
attacks. The following summaries accompany the exact timings and coefficients
in the [companion ledger](EvolutionCompanionLedger.md).

| Stable branch ID | Name | Transformed combat role |
| --- | --- | --- |
| `PowerAscension.AsphodelLegion.PhalanxOfTheDead` | Phalanx of the Dead | Three synchronized spear extension/recovery attacks per warrior; each thrust has its own hit set. |
| `PowerAscension.AsphodelLegion.MyrmidonCharge` | Myrmidon Charge | Main charging warrior, two independently damaging flankers and a broad landing sweep. |
| `PowerAscension.ShadesOfStyx.ChoirOfLament` | Choir of Lament | Three independent seeking spectral waves per shade, reserving distinct enemies and reacquiring dead targets. |
| `PowerAscension.ShadesOfStyx.SoulWeavers` | Soul Weavers | Five living soul tethers, three damage pulses per tether, then independent terminal eruptions; sparse targets retain all five tethers. |
| `PowerAscension.OssuaryArchers.BoneBallistae` | Bone Ballistae | Three parallel piercing siege bolts, each with its own terminal burst. |
| `PowerAscension.OssuaryArchers.RainOfTheOssuary` | Rain of the Ossuary | Seven rising arrows seek enemies before committing to staggered, independently damaging landings. |
| `PowerAscension.GraveCaptain.ColossusOfTheGrave` | Colossus of the Grave | Wide sweep, heavy slam and an additional expanding damaging shockwave. |
| `PowerAscension.GraveCaptain.StandardOfTheFallen` | Standard of the Fallen | Captain melee followed by five independently charging spectral warriors. |
| `PowerAscension.SoulHarvest.FerrymansPassage` | Ferryman's Passage | Traveling spirit skiff plus two separately damaging reaper escorts. |
| `PowerAscension.SoulHarvest.ReapingHost` | Reaping Host | Three alternating committed scythe passes, each dealing its own damage. |
| `PowerAscension.AlphaPack.HoundsOfHades` | Hounds of Hades | Pounce, three separately damaging head bites and landing impact. |
| `PowerAscension.AlphaPack.MoonHunt` | Moon Hunt | Two marking bites followed by a coordinated rush with two independently damaging hound escorts and landing. |
| `PowerAscension.MoonScythe.HarvestOrbit` | Harvest Orbit | Seeking crescent, three separately damaging revolutions around moving prey, then learned Return Flight. Every Lunar Volley blade retains the full sequence. |
| `PowerAscension.MoonScythe.SelenesDescent` | Selene's Descent | Separate seeking approach, tracked rise/crest, committed descent and independent landing impact, then learned Return Flight. |

## Reproducible validation entry points

- `ProjectRogue.Evolution.CommittedTransformations`: all 44 general branches;
  source attribution, no unowned healing, pause/rebase/reset, one-generation
  named Echoes, ordinary conditional upgrades and effects-strength parity.
- `ProjectRogue.Evolution.UnleashedAttackOwnershipAndScaling`: all 44 against
  lone enemy/moving boss/crowd; exact Pillars attack ownership and density parity;
  both Thunderbolt branches at Stormchain ranks 0–3; real Ion critical-hit
  fallback versus normal source exclusion; persistent cadence across frame
  partitions; protected Mercy healing. Writes `Saved/AscensionUnleashedMetrics.csv`.
- `ProjectRogue.Evolutions.SeekingMoonAndCompanionInheritance`: all Moon forms
  with moving/dead/scarce targets and finite return; all twelve companion
  branches; ordinary upgrades before and after activation; independent piece
  damage, real repeatable purchase behavior and pool cleanup.
- `Scripts/run_ascension_review.ps1`: controlled actual-game delivery capture.
  Normal-zoom spectacle and motion must be judged from completed captures,
  including sparse enemies, moving bosses, crowds and reduced effects.

Direct cast fixtures establish damage ownership and targeting, not a universal
per-second damage claim. Triggered powers also require their real basic-hit,
critical-hit, lost-Life or qualifying-kill conditions. Persistent fixtures may
include their normal recurring source emissions; measured totals must be read
alongside cast counts, lifetime and scenario rather than compared as identical
single-hit budgets.
