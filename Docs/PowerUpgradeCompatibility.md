# Power upgrade compatibility matrix — 0.24.0

This is a source-review inventory of all 38 independent powers, their 76 numerical
tracks, existing behavioral upgrades, and their two major Evolutions where
implemented. It is not a claim that every combination has been exercised in a
play session. Runtime tests and release captures remain separate evidence.

Every row also has its existing **Potency / Breadth** specialization family.
`RoguePowerRules.cpp` supplies damage/area modifiers; `RoguePowerTiming.cpp`
supplies specialization tempo, dedicated cadence and uncapped purchase cadence.
Base power rank/rarity, each attached track's own rank/rarity and the new purchase
weight remain separate inputs. Summon specializations retain their established
health/lifetime tradeoff rather than promising identical spell-radius behavior.

The numerical track names below are stable suffixes under
`PowerUpgrade.<ParentId>.<suffix>`. All listed parent ranks, numerical purchases,
behavior purchases, repeat purchases and meaningful rarity gains contribute
only to their own source cadence. Both branches inherit the same parent input
and keep the parent's stable source for damage attribution.

Consumer references:

- **D** — `RogueDivinity.cpp`: automatic casts, critical/kill/damage triggers,
  source-specific basic-attack release credit, summon requests and soul income.
- **M** — `RoguePowerMotion.cpp`: base traveling cores, crests, rain and rifts.
- **G** — `RogueMasteryPowers.cpp`: ground attacks, Cinder profile, Moon profile,
  bloom growth/pulses, projectile release and banked Brand input.
- **N** — `RoguePanPowers.cpp`: vines, flock pulses, orbit/contact damage.
- **P** — `RogueProjectile.cpp`: per-projectile captured stats, statuses and Echo.
- **L** — `RoguePowerEvolutionRuntime.cpp`: existing ordinary behavioral callbacks,
  captured single Echo and protected healing effects.
- **E** — `RoguePowerAscensionRuntime.cpp`: major Evolution Build/Deliver/Finish;
  scalar inputs enter Begin, branch-specific shape uses Build, effects use Deliver.
- **S** — `RogueSummon.cpp`, `RogueSummonAscension.cpp`,
  `RogueSummonDirector.cpp` and `RogueSoulHarvest.h`: live source requests,
  ordinary/evolved attacks and retained summon behavioral effects.
- **H** — `RogueMoonAscension.cpp`: reserved targets, orbit/descent and returns.

“Deferred” is deliberate: these nine Legendary-only single-rank parents have no
major Evolution in this release. Their ordinary upgrades and cadence still work.

| Parent | Numerical tracks | Existing behavioral upgrades | Major Evolution 1 / 2 | Consumers and source review |
| --- | --- | --- | --- | --- |
| Thunderbolt (`Thunderbolt`) | Range, Cadence | Conduction; Storm Memory | Storm Sovereign / Thunderhead | **D, E**. Target selection and cast clock; Stormchain count and damage; High Voltage damage and jump distance; conditional Conduction and captured Storm Memory Echo. |
| Static Field (`StaticField`) | Force, Speed | Resonant Pulse; Charged Perimeter | Storm Cage / Ball Lightning | **D, M, E**. Flat pulse damage and moving-core speed; evolved edge/core/satellite speed and damage; Perimeter tests the evolved outer regions; named Echo groups survive. |
| Ion Sparks (`IonSparks`) | Strength, Speed | Grounding; Forked Spark | Living Lightning / Storm Loom | **D, M, E**. Captured-critical fraction, travel speed and trigger recovery; Fork expands evolved branching; Grounding applies to the original source target after delivery. |
| Olympian Tempest (`OlympianTempest`) | Range, Cadence | Storm Focus; Storm Brand | Deferred / Deferred | **D**. Target range and timed strikes; Storm Focus captures one Echo per root hit; Storm Brand electrifies. No current major Evolution. |
| Blood Nova (`BloodNova`) | Strength, Area | Blood Price; Open Wounds | Crimson Maelstrom / Sanguine Spears | **D, M, E**. Direct damage, radius, bleed and cadence; Open Wounds checks prior bleed per hit; Blood Price retains its separate healing cap and cooldown. |
| Wrath of Ares (`WrathOfAres`) | Strength, Area | Blood Inheritance; Last Rites | Deferred / Deferred | **D, L**. Kill-trigger explosion damage, radius and recovery; Blood Inheritance bleed and Last Rites Echo. No current major Evolution. |
| Frost Nova (`FrostNova`) | Strength, Cadence | Brittle; Cold Snap | Winter's Crown / Glacial Rupture | **D, E**. Pulse damage and cast interval; Deep Freeze radius and slow; Brittle checks existing chill; Cold Snap remains a captured single Echo. |
| Eternal Winter (`EternalWinter`) | Ice, Cadence | Whiteout; Winter Shelter | Deferred / Deferred | **D, M, L**. Shared hail-release damage and charge-start interval; movement still chooses release timing; Whiteout Echo and Winter Shelter guard. No current major Evolution. |
| Tidal Wave (`TidalWave`) | Agony, Speed | Ebb; Crest | Poseidon's Charge / Breaker of Shores | **D, M, E**. Signed flat-damage drawback remains on each root component; faster cast and travel; evolved three-lane/second-crash geometry inherits values; Ebb and Crest retained. |
| Undertow (`Undertow`) | Strength, Area | Deep Undertow; Crushing Pressure | Sovereign Current / Abyssal Geysers | **D, E**. Pulse damage, radius and interval; inner-half Pressure check before push; Deep Undertow retains outward displacement and source-specific vulnerability. |
| Riptide (`Riptide`) | Force, Speed | Twin Wake; Receding Water | Poseidon's Trident / Serpent Wake | **D, M, E**. Flat damage plus Force reach, travel speed and owned release credit; evolved prongs/serpent inherit reach; Twin Wake and Receding Water remain secondary actions. |
| Deluge (`Deluge`) | Strength, Area | Aftertide; Calm Waters | Deferred / Deferred | **D, M, L**. Per-landing damage and impact area; cast rate accelerates; Aftertide Echo and Calm Waters retain independent healing protection. No current major Evolution. |
| Retaliation (`Retaliation`) | Strength, Area | Counterblast; Resolve | Bronze Avenger / Spear Tribunal | **D, M, E**. Counterstrike damage, area and recovery; evolved guardian/spears inherit both scalars; Counterblast Echo and Resolve guard remain source-scoped. |
| Sacred Ground (`SacredGround`) | Force, Area | Consecration; Mercy | Athena's Procession / Pillars of Judgment | **D, M, E**. Base pulse shares its flat damage budget; evolved attacks each receive the inherited component. Consecration Echo and Mercy keep protected healing; Force copy changes after Evolution. |
| Divine Reprisal (`DivineReprisal`) | Area, Speed | Binding Light; Crossfire | Sentinels of Light / Prismatic Judgment | **D, P, E**. Bolt area/travel speed and independent release credit; evolved guard blades/crossing bursts inherit area/speed; Crossfire selects distinct targets and Binding applies source vulnerability. |
| Unbroken Oath (`UnbrokenOath`) | Strength, Area | Vigilant Oath; Respite | Deferred / Deferred | **D, L**. Low-Life burst damage, radius and offensive recovery; Vigilant Oath changes threshold; Respite keeps its 40s healing sequence lock. No current major Evolution. |
| Wild Hunt (`WildHunt`) | Force, Speed | Barbed Flight; Scattering Hunt | Deferred / Deferred | **D, P**. Flat arrow damage, flight speed and independent release credit; Barbed Flight affects original arrows, Scattering Hunt creates non-recursive children. No current major Evolution. |
| Asphodel Legion (`AsphodelLegion`) | Strength, Cadence | Legion Cleave; Shield Wall | Phalanx of the Dead / Myrmidon Charge | **D, S**. Maintained formation damage and attack interval; both spear/charge forms consume the updated request; Legion Cleave and Shield Wall apply inside evolved hit handling. |
| Shades of Styx (`ShadesOfStyx`) | Strength, Cadence | Haunting; Soul Chill | Choir of Lament / Soul Weavers | **D, S**. Ghost damage and attack interval; wave/tether forms preserve summon stats; Haunting and Soul Chill carry through evolved status handling. |
| Ossuary Archers (`OssuaryArchers`) | Strength, Cadence | Barbed Arrows; Archer Crossfire | Bone Ballistae / Rain of the Ossuary | **D, S**. Archer damage and attack interval; piercing siege and rain pieces each retain source stats; Barbed Arrows and Archer Crossfire apply once through evolved hit handling. |
| Grave Captain (`GraveCaptain`) | Strength, Cadence | Commanding Blow; Crushing Blow | Colossus of the Grave / Standard of the Fallen | **D, S**. Captain damage and attack cadence; colossus/standard shapes inherit attack range, health and lifetime; Commanding Blow and Crushing Blow remain conditional. |
| Soul Harvest (`SoulHarvest`) | Strength, Cadence | Soul Rend; Harvest Echo | Ferryman's Passage / Reaping Host | **D, S**. One factory rebuilds damage, attack interval, health, lifetime and reach for new, queued and living harvested ghosts. Skiff/reaper shapes preserve finite lifetime; Soul Rend and Harvest Echo retained. Timed soul income runs every playing frame; kill-count income remains a separate trigger. |
| Funeral Rites (`FuneralRites`) | Strength, Area | Mourning; Communion | Funeral Pyre / Dirge of the Fallen | **D, E**. Summon-kill burst damage, radius and recovery; pyre/procession inherit scalars; Mourning captured Echo and Communion protected healing remain non-recursive. |
| Army of the Forgotten (`ArmyOfForgotten`) | Strength, Cadence | Veteran Cleave; Last Stand | Deferred / Deferred | **D, S**. Maintained veteran damage and attack interval; Veteran Cleave and Last Stand use their real conditions. No current major Evolution. |
| Procession of Styx (`ProcessionOfStyx`) | Strength, Cadence | Grave Chill; Haunting Echo | Deferred / Deferred | **D, S**. Maintained ghost damage and attack interval; Grave Chill and Haunting Echo retained; existing all-ghost benefit remains distinct. No current major Evolution. |
| Stolen Time (`StolenTime`) | Blast, Area | Time Echo; Borrowed Moment | Deferred / Deferred | **D, M, L**. Rift direct damage, size and cast interval; contact retains its authored double-damage alternative; Time Echo and Borrowed Moment retained. No current major Evolution. |
| Alpha (`AlphaPack`) | Strength, Cadence | Pack Tactics; Hamstring | Hounds of Hades / Moon Hunt | **D, S**. Wolf damage and attack cadence; pounce/multi-bite and coordinated-rush forms inherit stats; Pack Tactics and Hamstring retain conditions without capping population. |
| Thornlash (`Thornlash`) | Strength, Speed | Branching Vines; Hooked Barbs | Hydra Vines / Labyrinth of Thorns | **N, E**. Vine damage, actual growth speed, rank-based ray count and repeat interval; Hydra and network use earned count; Branching remains 40% and cannot branch; Hooked Barbs scales per hit. |
| Bird Swarm (`BirdSwarm`) | Strength, Cadence | Harrier Flight; Clipping Wings | Stymphalian Flight / Murder of the Storm | **N, E**. Flock hit damage and pulse interval; evolved bird/flock bodies each inherit source damage; Harrier Flight's third pulse and Clipping Wings apply to evolved delivery. |
| Stone Ward (`StoneWard`) | Force, Speed | Charged Impact; Stone Shards | Titan's Boulder / Mountain's Embrace | **N, E**. Flat contact damage and orbit speed; rank controls stone count; recurring boulders/monolith eruptions inherit damage/count/orbit interval. Charged Impact and Stone Shards remain on stone contacts. |
| Ember Fan (`EmberFan`) | Agony, Speed | Flashover; Backdraft | Breath of Typhon / Phoenix Descent | **G, E**. Signed damage drawback, cast rate and front travel speed; dragon/phoenix use source speed and full per-emission damage; Flashover checks Burning; Backdraft remains one captured Echo. |
| Cinder Trail (`CinderTrail`) | Strength, Duration | Banked Heat; Clinging Ash | Road of Phlegethon / Ashen Pursuers | **G, E**. Shared trail-tick damage and patch lifetime; longer patches extend molten paths and sustain pursuers; both Evolutions keep full base trail ticks; Banked Heat and Clinging Ash retained. |
| Fault Line (`FaultLine`) | Strength, Speed | Aftershock; Fracture | Titan's Uprising / Molten Divide | **G, E**. Fissure damage and advance speed; uplift/cleft phases use inherited speed; Aftershock and Fracture retain captured Echo/source vulnerability. |
| Granite Ring (`GraniteRing`) | Strength, Speed | Return Wave; Stone Resonance | Crown of the Mountain / Seismic Crucible | **G, E**. Ring damage and expansion speed; rolling slabs/crucible use inherited speed; Return Wave adds real return attacks and Stone Resonance remains outer-region conditional. |
| Moon Scythe (`MoonScythe`) | Big, Speed | Return Flight; Moonwake; Lunar Volley | Harvest Orbit / Selene's Descent | **G, P, H**. Full Moon damage/size/reach and Momentum travel speed apply to each crescent; both seeking Evolution shapes inherit all blades; Lunar Volley count, Return Flight and Moonwake retained. |
| Pestilent Bloom (`PestilentBloom`) | Strength, GrowthSpeed | Contagion; Wither | Wandering Plague / Garden of Persephone | **G, E**. Bloom damage and actual growth time; walking/four-flower forms use shorter pulse periods throughout lifetime; Early Blossom grows reach sooner; Wither and Contagion remain source-limited. |
| Frozen Spikes (`FrozenSpikes`) | Strength, Range | Second Eruption; Brittle Ice | Glacial Colonnade / Winter's Pursuit | **G, E**. Sequence damage and eruption reach pass into column/pursuit destinations; cast interval improves; Second Eruption captured Echo and Brittle Ice condition retained. |
| Searing Brand (`SearingBrand`) | Strength, HeatGrowth | Kindled Burst; Lingering Brand | Typhon's Brand / Phoenix Seal | **G, E**. Direct captured damage, stored-heat growth and trigger recovery; dragon/phoenix retain heat payoff; Kindled Burst and Lingering Brand apply without recursive Brands. |

## Timing review findings

The all-parent purchase test exercises both numerical families and rarity-only
promotions for every row. The uncapped test covers repeated Lunar Volley before
and after Evolution. Neither replaces an actual check of every branch shape.
The final source inventory contains exactly 38 unique parent rows and 76
numerical tracks. Every listed numerical effect has a source-specific runtime
consumer; shared damage, area and timing APIs retain the parent identity.

The review found these integration issues and confirmed their source fixes.
The five new cadence tests passed again in `Unleashed02`, including the later
preview assertions; see `UnleashedCadenceAndScaling.md` for their exact scope.
The companion inheritance fixture passed its targeted `Unleashed03` rerun.

1. Moon profile parent-rank previews now pass the proposed rank and rarity into
   `GetPowerInterval`, avoiding the previous live cooldown beside next damage.
2. Cinder trail, Bird Swarm and persistent evolved Stone/Cinder clocks now
   drain every earned repeat during a long frame and retain fractional clock
   remainder instead of imposing a per-frame attack limit.
3. Purchases preserve the completed fraction of pending source timers,
   Bird accumulation, Cinder ticks and timed soul income. Protected healing and
   summon reformation clocks remain untouched. Persistent evolved clocks use
   the same rescaling through their own runtime API.
4. Weapon cadence previews use the refreshed combat interval. Ordinary attacks
   keep the established technical safeguard. `ARogueHero::RefreshStats` rescales
   the remaining weapon attack countdown and pending windup by the
   previous/next combat interval. Every explicit weapon attachment participates,
   including Moonlit Renewal. Its offensive investment speeds Sword Slash;
   its separate Life-per-second regeneration formula remains unchanged.
5. Authored travel/animation stages and fixed Echo delays are distinct from
   recurring attack clocks. Faster source casts and recurring internal pulses
   are required; indiscriminately shortening status/healing/visual lifetimes is
   not part of cadence investment.
6. Stormchain's full-damage jump wording now matches both base and evolved
   Thunderbolt: evolved Thunderbolt chain retention is 1. Ion Sparks retains its
   separate authored branching attenuation.
7. Soul Harvest no longer retains the purchase state captured by an old burst
   request. Its shared source factory now serves new, queued and living ghosts;
   owner summon multipliers apply once in `EffectiveRequest`. Timed income no
   longer waits on the 0.8-second formation maintenance pass.
8. Soul Harvest lifetime text includes source specialization and owner duration.
   Searing Brand Potency labels its base recovery penalty and explains that
   purchase cadence offsets it, matching the faster final interval. Targeted
   preview assertions were added after `Unleashed01` and passed in `Unleashed02`.

9. Static Field's base core stops pulse catch-up when combat opens a menu and
   remains active until its due lifetime pulses have been delivered. It no
   longer consumes queued pulses while `Pulse` is unable to deal damage.
10. Base summon windup progress now rescales with its attack interval, alongside
    the attack countdown and evolved action progress. The companion inheritance
    fixture includes an exact remaining-fraction assertion for this change.

The final audit follow-ups above are confirmed in source and the named later
native runs. The release validation report records the complete test set,
capture coverage and any fixture corrections; this source matrix does not
substitute for that report.

No entry grants ownership of another power, advances another parent's Evolution
progress, or adds a seventh acquired power. Shared weapon/summon passives remain
outside those ownership rules. Additional emitted attacks preserve captured
Echo constraints and source-specific behavior guards.
