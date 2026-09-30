# Power upgrade coverage

## September 30, 2026 Lunar Volley follow-up

The existing Twin Moons behavior is now displayed as **Lunar Volley** and can
be learned repeatedly. Rank N adds N simultaneous crescents to the original
one, with 70% damage per blade after the first purchase. Its stable ID and
catalog position are unchanged. This is an exception to the single-purchase
behavior rules in the historical sections below; the 76 ordinary tracks and
the 38 independent power identities remain intact. See
[Lunar Volley and timing previews](LunarVolleyAndCadence.md).

## September 30, 2026 runtime retrofit

The current catalog adds two ordinary numerical/delivery tracks for every one
of the **38 independent powers**, alongside their retained behavioral choices
and mutually exclusive Potency/Breadth specializations. New major Evolutions
remain deferred. The new IDs are `PowerUpgrade.<Parent>.<Key>`; all existing
`PowerEvolution.*` IDs, mastery receipts and acquisition rules remain intact.
No new independent power or automatic mastery quest was appended in this pass.

Values below are Common rank-one increments from `RoguePowerUpgrades.cpp`.
Tracks normally have three ranks and scale with their own upgrade rarity.
Relentless Wave has **two ranks**: its signed flat penalty remains safe even
on a Common rank-one parent with a Legendary upgrade. Cadence is increased
attack rate (interval divided by `1 + bonus`), not the same percentage removed
from cooldown. Flat additions, damage percentages, source modifiers and the
parent's normalized rarity-scaled raw component remain separate.

| Parent | First new ordinary family | Second new ordinary family |
| --- | --- | --- |
| Thunderbolt | Far Thunder: +15% targeting range | Swiftness: +10% cadence |
| Static Field | Force: +10 flat pulse damage | Momentum: +15% core travel speed |
| Ion Sparks | Strength: +20% damage | Momentum: +15% spark travel speed |
| Olympian Tempest | Storm Reach: +15% targeting range | Swiftness: +10% storm cadence |
| Blood Nova | Strength: +20% damage | Reach: +10% size/reach |
| Wrath of Ares | Strength: +20% damage | Reach: +15% size/reach |
| Frost Nova | Strength: +20% damage | Swiftness: +10% cadence |
| Eternal Winter | Heavy Hail: +30% hail damage | Swiftness: +10% release cadence |
| Tidal Wave | Relentless Wave: +20% cadence, −20 flat hit damage | Momentum: +15% crest speed |
| Undertow | Strength: +20% damage | Reach: +15% size/reach |
| Riptide | Force: +10 flat hit damage and +20% lance reach | Momentum: +15% lance speed |
| Deluge | Strength: +20% damage | Reach: +15% size/reach |
| Retaliation | Strength: +20% damage | Reach: +15% size/reach |
| Sacred Ground | Force: +600 total shared pulse damage | Reach: +10% size/reach |
| Divine Reprisal | Reach: +10% size/reach | Momentum: +15% bolt speed |
| Unbroken Oath | Strength: +20% damage | Reach: +15% size/reach |
| Wild Hunt | Force: +10 flat arrow damage | Momentum: +15% arrow speed |
| Asphodel Legion | Strength: +20% summon damage | Swiftness: +10% summon attack rate |
| Shades of Styx | Strength: +20% summon damage | Swiftness: +10% summon attack rate |
| Ossuary Archers | Strength: +20% summon damage | Swiftness: +10% summon attack rate |
| Grave Captain | Strength: +20% summon damage | Swiftness: +10% summon attack rate |
| Soul Harvest | Strength: +20% summon damage | Swiftness: +10% summon attack rate |
| Army of the Forgotten | Strength: +20% summon damage | Swiftness: +10% summon attack rate |
| Procession of Styx | Strength: +20% summon damage | Swiftness: +10% summon attack rate |
| Alpha | Strength: +20% summon damage | Swiftness: +10% summon attack rate |
| Funeral Rites | Strength: +20% damage | Reach: +15% size/reach |
| Stolen Time | Rift Force: +10% detonation damage | Reach: +15% size/reach |
| Thornlash | Strength: +20% damage | Quickening Vines: +20% vine growth speed |
| Bird Swarm | Strength: +20% damage | Swiftness: +10% offensive pulse cadence |
| Stone Ward | Force: +5 flat contact damage | Stone Orbit: +15% orbit speed |
| Ember Fan | Relentless Wave: +20% cadence, −20 flat hit damage | Momentum: +15% front speed |
| Cinder Trail | Strength: +20% damage | Lasting Embers: +20% patch lifetime |
| Fault Line | Strength: +20% damage | Momentum: +15% propagation speed |
| Granite Ring | Strength: +20% damage | Momentum: +15% propagation speed |
| Moon Scythe | Full Moon: +15% damage and +10% blade size/reach | Momentum: +15% blade speed |
| Pestilent Bloom | Strength: +20% damage | Early Blossom: +25% growth speed |
| Frozen Spikes | Strength: +20% damage | Ice Advance: +15% lane reach |
| Searing Brand | Strength: +20% damage | Gathering Heat: +20% ready-heat growth speed |

The matrix records implemented metadata/runtime hooks. See
[integrated validation](Validation-PowerRetrofit.md) for completed checks and
limits, and [Power numerical baselines](PowerNumericalBaselines.md)
for source anchors and [Mastery delivery validation](Validation-MasteryMotion.md)
for the exact Bloom, Frozen Spikes, Ember Fan, Searing Brand and Moon Scythe
delivery, ordinary upgrade hooks, preserved effects, numerical curves and
focused tests. Bloom now has a targeted seed, changing living footprint and
eight half-second pulses; Searing Brand banks at most +50% direct damage while
ready and releases only after an eligible critical basic hit. Neither includes
free optional source transformations.

The September 17 sections below are historical. Where their fixed percentages
or immediate-delivery descriptions differ, the current runtime and the
September 30 component ledger take precedence. In particular, the current
Brittle Ice bonus remains 25%, and named captured Echoes use the shared Echo
damage rule instead of older isolated ratios.

## September 17, 2026 baseline

## Acquisition and compatibility

Each run still starts with the selected weapon and no independent powers. The two exploration scrolls and four designated timed-elite scrolls provide six collectible acquisition opportunities. Levels improve the free weapon, passives and already owned powers. The new catalog adds no independent power, scroll, starting grant or passive limit.

The 38 independent powers each retain Potency and Breadth and have at least two early behavioral upgrades. The mobility follow-up adds Twin Moons as Moon Scythe's third behavior: **77 behavioral choices** in total. Potency and Breadth remain mutually exclusive within a run; the behaviors can coexist with each other and with one mastery specialization. Thunderbolt also retains Stormchain/High Voltage, Frost Nova retains Deep Freeze, and Stone Ward retains Living Stone.

Every behavior requires its named parent to be owned at any rank, uses one fixed rank, and has no mastery or run-level gate beyond acquisition of that parent. Conditional upgrades also require a currently usable source for their condition. Conduction needs Static Field, Ion Sparks with Grounding, or Olympian Tempest with Storm Brand. Ember Fan Flashover needs another burning source, Backdraft, or a cooldown shorter than 3s. Blood Nova Blood Price/Open Wounds need another bleeding source or a cooldown shorter than 3s. Frost Nova Brittle and Frozen Spikes Brittle need another chill/slow source, their own echo, or cooldowns shorter than 3s and 2s respectively. These checks use current cooldown modifiers and apply to locks, rerolls and fallback offers. Legendary parents retain their existing acquisition requirements. Behavior upgrades never enter scroll drafts, never consume another power slot, and cannot appear as empty rarity promotions after being learned. They appear as Common offers because rarity has no effect on their fixed mechanics. Locks, rerolls, banishes, restored drafts and fallback choices all use the same ownership/source rules.

Stable upgrade IDs use `PowerEvolution.<ParentId>.<Key>`. All 163 existing catalog entries retain their indices; new entries append after them. Existing mastery and quest IDs are unchanged. Glacial Trail keeps all three mastery definitions and their earned permanent XP receipts even though its category changed. Glacial Trail is now a passive, like Breakwater, Slipstream and Second Wind. Its legacy Potency/Breadth entries and mastery links remain at their original indices and require the owned passive. Cinder Trail remains an independent movement-triggered power.

## Existing mastery choices

For every independent power below: **Potency** requires Mastery I, parent rank min(2, maximum rank), and run level 8; **Breadth** requires Mastery II and the same rank/level. Learning either excludes the other. Earned mastery remains mandatory and all saved IDs remain unchanged.

For autonomous powers and summons, Common Potency supplies +50% damage with -8% area/range. Rarity scales the benefit to a +90% damage cap; the penalty stops at -12%. Common Breadth supplies +30% area/range, 10% shorter cooldown duration and -5% damage. Promotion caps are +50% area, 20% shorter cooldown and -10% damage. Summons substitute health/lifetime for area and use tempo for attack intervals. Cinder Trail Breadth also improves patch lifetime and tick interval with the same caps.

Five weapon-triggered powers deliberately retain their prior specialization values: Ion Sparks, Riptide, Divine Reprisal, Wild Hunt and Searing Brand. Their Common Potency remains +40% damage/-8% area and Breadth +20% area/-10% damage/5% shorter cooldown. Searing Brand has no area tradeoff and retains its +20% Potency cooldown penalty or -20% Breadth cooldown duration. This exception avoids a blanket multiplier on effects that already inherit weapon cadence. Actual rank/rarity previews use the same shared specialization calculation as combat.

## Behavioral choices by parent

The parent-owned prerequisite above applies to every row. Each entry below names its stable suffix in parentheses. Repeated/status effects retain source attribution; secondary effects cannot recursively reproduce themselves. Damage ratios use that power's hit or cast damage unless stated otherwise. Healing uses the existing combat-healing modifiers. Slow effects respect the implemented elite/boss resistances. Terrain, lifetime and projectile/summon budgets continue to apply.

| Parent ID | First behavioral choice | Second behavioral choice |
| --- | --- | --- |
| `Thunderbolt` | **Conduction** (`Conduction`): When Thunderbolt strikes an electrified enemy, discharge 40% of its hit damage to up to 3 other enemies within 140 range. Once per cast. | **Storm Memory** (`StormMemory`): After 0.45s, repeat each Thunderbolt strike at 30% damage against the same surviving enemy. Repeats cannot repeat again. |
| `StaticField` | **Resonant Pulse** (`Echo`): Every third Static Field pulse repeats after 0.6s at 90% damage. | **Charged Perimeter** (`Perimeter`): Enemies in Static Field's outer half are slowed by 65% for 3s and take 15% more Static Field damage during that time. Elites and bosses resist the slow. |
| `IonSparks` | **Grounding** (`Grounding`): When Ion Sparks reaches another enemy, electrify the original enemy for 3s: +15% lightning damage taken. | **Forked Spark** (`Fork`): Ion Sparks jumps to a second distinct enemy within 450 range, dealing 50% of the first spark's damage. |
| `OlympianTempest` | **Storm Focus** (`StormFocus`): After 0.4s, repeat each of the storm's strikes at 30% damage against those surviving enemies. Repeats cannot repeat again. | **Storm Brand** (`StormBrand`): Enemies struck by Olympian Tempest are electrified for 3s: +15% lightning damage taken. |
| `BloodNova` | **Blood Price** (`BloodPrice`): For each already bleeding enemy hit by Blood Nova, restore 1 Life, up to 5 Life per cast. Combat healing bonuses and reductions apply. | **Open Wounds** (`OpenWounds`): Against already bleeding enemies, Blood Nova applies a 100% stronger bleed for 3s. Bleeds refresh the strongest effect. |
| `WrathOfAres` | **Blood Inheritance** (`BloodInheritance`): Wrath of Ares explosions also apply bleeding for 3s, dealing 3 damage per second before power scaling. Bleeds refresh the strongest effect. | **Last Rites** (`LastRites`): After 0.6s, repeat the explosion at 50% damage. The repeat cannot trigger another explosion. |
| `FrostNova` | **Brittle** (`Brittle`): Frost Nova deals 35% more hit damage to enemies that are already chilled or slowed. | **Cold Snap** (`ColdSnap`): After 0.65s, Frost Nova repeats at its original center with 35% damage and 70% radius. |
| `EternalWinter` | **Whiteout** (`Whiteout`): After 0.75s, repeat the blizzard at its original center with 50% damage. | **Winter Shelter** (`WinterShelter`): Casting Eternal Winter grants 15% damage reduction for 2s. Repeated casts refresh the duration. |
| `TidalWave` | **Ebb** (`Ebb`): After 0.7s, repeat Tidal Wave at its original center with 40% damage. | **Crest** (`Crest`): Tidal Wave pushes ordinary enemies up to 65 distance away. Struck enemies take 15% more Tidal Wave damage for 3s. Solid terrain stops the push; elites and bosses cannot be pushed. |
| `Undertow` | **Deep Undertow** (`RiptideWell`): Undertow knocks ordinary enemies 60 distance farther away, up to 150 total. Ordinary enemies hit take 15% more Undertow damage for 3s. Solid terrain stops the knockback; elites, bosses and intact shield-ring members cannot be knocked back. | **Crushing Pressure** (`Pressure`): Enemies in Undertow's inner half take 35% more damage from the pulse, using their positions before the push. |
| `Riptide` | **Twin Wake** (`TwinWake`): Riptide creates two side waves, 140 distance to either side, each with 100 radius and 30% damage. | **Receding Water** (`RecedingWater`): After 0.6s, repeat Riptide at its original center with 45% damage. |
| `Deluge` | **Aftertide** (`Aftertide`): After 1s, repeat Deluge at its original center with 35% damage. The repeat grants no additional healing. | **Calm Waters** (`Sanctuary`): If you remain within the original surge after 1s, restore 5 additional Life. Combat healing bonuses and reductions apply. |
| `Retaliation` | **Counterblast** (`Counterblast`): After 0.5s, repeat Retaliation at its original center with 50% damage. | **Resolve** (`Resolve`): When Retaliation triggers, gain 15% damage reduction for 1.5s. Repeated triggers refresh the duration. |
| `SacredGround` | **Consecration** (`Consecration`): After 0.8s, repeat Sacred Ground at its original center with 35% damage. The repeat grants no additional healing. | **Mercy** (`Mercy`): For each enemy hit by Sacred Ground, restore 1 additional Life, up to 3 Life per cast. Combat healing bonuses and reductions apply. |
| `DivineReprisal` | **Binding Light** (`Binding`): Sacred bolts slow enemies by 25% for 2s. Affected enemies take 15% more Divine Reprisal damage during that time. Elites and bosses resist the slow. | **Crossfire** (`Crossfire`): Aim the two sacred bolts at distinct nearby enemies within 700 range when available. |
| `UnbrokenOath` | **Vigilant Oath** (`EarlyOath`): Unbroken Oath can trigger below 45% Life instead of 35%. Its existing cooldown still applies. | **Respite** (`Respite`): After Unbroken Oath triggers, restore 2% Maximum Life after 1s, 2s and 3s. Combat healing bonuses and reductions apply. |
| `WildHunt` | **Barbed Flight** (`BarbedFlight`): Wild Hunt's original arrows apply bleeding for 3s, dealing 3 damage per second before power scaling. Split arrows do not bleed. Bleeds refresh the strongest effect. | **Scattering Hunt** (`ScatteringHunt`): A Wild Hunt arrow's first impact creates two weaker arrows dealing 35% damage. These arrows cannot split again or trigger basic attack effects. |
| `FuneralRites` | **Mourning** (`Mourning`): After 0.7s, repeat the funeral burst at its original center with 50% damage. The repeat cannot trigger another burst. | **Communion** (`Communion`): When Funeral Rites triggers, restore 2 Life. Its existing cooldown and combat healing modifiers apply. |
| `StolenTime` | **Time Echo** (`TimeEcho`): After 1s, repeat the time pulse at its original center with 40% damage. | **Borrowed Moment** (`BorrowedMoment`): After the time pulse, gain +15% movement speed for 1.5s. Temporary movement bonuses combine up to +20%. Repeated pulses refresh the duration. |
| `EmberFan` | **Flashover** (`Flashover`): Ember Fan deals 35% more hit damage to enemies that are already burning. | **Backdraft** (`Backdraft`): After 0.35s, repeat the fire cone at its original position and direction with 40% damage. The repeat cannot echo again. |
| `CinderTrail` | **Banked Heat** (`BankedHeat`): Each consecutive trail hit against an enemy adds 10% damage, up to 50%. The bonus resets when that enemy leaves the fire. | **Clinging Ash** (`ClingingAsh`): Trail hits slow enemies by 20% for 1s and make them take 15% more Cinder Trail damage during that time. Elites and bosses resist the slow. Overlapping patches share one damage interval. |
| `FaultLine` | **Aftershock** (`Aftershock`): After the fissure finishes, wait 0.5s, then send another along the same path at 40% damage. Each fissure hits each enemy once. | **Fracture** (`Fracture`): Enemies struck by Fault Line take 15% more Fault Line damage for 2s. Repeated hits refresh the effect. |
| `GraniteRing` | **Return Wave** (`ReturnWave`): After expanding, the stone ring contracts with 50% damage. Each enemy can be struck once during each pass. | **Stone Resonance** (`Resonance`): Enemies struck in Granite Ring's outer half are slowed by 25% for 2s and take 15% more Granite Ring damage during that time. Elites and bosses resist the slow. |
| `MoonScythe` | **Return Flight** (`ReturnFlight`): At maximum distance or on hitting terrain, the crescent returns to you at 50% damage, following you as you move. It hits each enemy once per pass and returns through terrain without dealing damage inside it. | **Moonwake** (`Moonwake`): Crescent hits slow enemies by 25% for 2s and make them take 15% more Moon Scythe damage during that time. Elites and bosses resist the slow. |
| `PestilentBloom` | **Contagion** (`Contagion`): When an enemy dies inside a bloom, spread Decay to up to 3 other enemies within 100 range. Once per second across all blooms; Decay refreshes its strongest effect. | **Wither** (`Wither`): Enemies hit inside a bloom are slowed by 20% for 1s and take 15% more Pestilent Bloom damage during that time. Elites and bosses resist the slow. |
| `FrozenSpikes` | **Second Eruption** (`SecondEruption`): After 0.4s, erupt again at the original marked ground with 50% damage. The repeat cannot erupt again. | **Brittle Ice** (`Brittle`): Frozen Spikes deals 40% more hit damage to enemies that are already chilled or slowed. |
| `SearingBrand` | **Kindled Burst** (`Flashover`): Branding an already burning enemy creates a 90-radius burst dealing 35% of the brand's hit damage. The burst cannot trigger another brand. | **Lingering Brand** (`LingeringBrand`): Searing Brand's burning lasts 5s instead of 3s. Repeated burning refreshes the strongest effect. |
| `Thornlash` | **Branching Vines** (`Branching`): Each primary vine sends branches from its target to up to 2 other enemies within 100 range, outside the primary paths. Branches grow for 0.18s and deal 40% damage along their paths. Each enemy is hit once per cast; branches cannot branch again. | **Hooked Barbs** (`Barbs`): Thornlash applies bleeding for 3s, dealing 20% of each hit's damage per second. Weaker branches apply weaker bleeds. Bleeds refresh the strongest effect. |
| `BirdSwarm` | **Harrier Flight** (`Harrier`): Every third Bird Swarm pulse deals 90% more damage. | **Clipping Wings** (`Hamstring`): Bird Swarm pulses slow enemies by 20% for 1s and make them take 15% more Bird Swarm damage during that time. Elites and bosses resist the slow. |
| `StoneWard` | **Charged Impact** (`ChargedImpact`): Every third hit from each rock deals 90% more damage and slows its target by 30% for 1s. Elites and bosses resist the slow. | **Stone Shards** (`Shards`): Each rock contact sends one shard at another enemy within 90 range, dealing 30% damage. Shards cannot create more shards and do not prevent later rock contact damage. |
| `AsphodelLegion` | **Legion Cleave** (`Cleave`): Every third warrior attack cleaves up to 2 additional enemies within 80 range for 90% damage. | **Shield Wall** (`ShieldWall`): While within 240 distance of you, Asphodel Legion warriors take 35% less damage and deal 15% more damage. |
| `ShadesOfStyx` | **Haunting** (`Haunting`): Ghost attacks make their target take 30% more summon damage for 3s, replacing the usual 10%. Repeated hits refresh the effect. | **Soul Chill** (`SoulChill`): Ghost attacks slow enemies by 25% for 1s and make them take 20% more Shades of Styx damage during that time. Elites and bosses resist the slow. |
| `OssuaryArchers` | **Barbed Arrows** (`BarbedArrow`): Bone arrows apply bleeding for 3s, dealing 25% of the arrow's damage per second. Bleeds refresh the strongest effect. | **Archer Crossfire** (`Crossfire`): Every third archer attack fires a second arrow after 0.18s at 100% damage. The additional arrow cannot repeat this effect. |
| `GraveCaptain` | **Commanding Blow** (`CommandingBlow`): Every third captain attack deals 100% more damage. | **Crushing Blow** (`CrushingBlow`): Captain attacks slow enemies by 30% for 1.5s and make them take 20% more Grave Captain damage during that time. Elites and bosses resist the slow. |
| `AlphaPack` | **Pack Tactics** (`PackTactics`): Wolf attacks deal 30% more damage while another wolf is within 150 distance of the attacker. | **Hamstring** (`Hamstring`): Wolf bites slow enemies by 25% for 1s and make them take 20% more Alpha Pack damage during that time. Elites and bosses resist the slow. |
| `ArmyOfForgotten` | **Veteran Cleave** (`VeteranCleave`): Every third veteran attack cleaves up to 2 additional enemies within 80 range for 90% damage. | **Last Stand** (`LastStand`): Veterans below 50% Life deal 60% more attack damage and take 30% less damage. |
| `ProcessionOfStyx` | **Grave Chill** (`GraveChill`): Procession ghosts slow enemies by 30% for 1.5s and make them take 20% more Procession of Styx damage during that time. Elites and bosses resist the slow. | **Haunting Echo** (`HauntingEcho`): Every third Procession ghost attack repeats against the same target after 0.18s at 100% damage. The repeat cannot echo again. |
| `SoulHarvest` | **Soul Rend** (`SoulRend`): Harvested ghosts apply bleeding for 3s, dealing 30% of their attack damage per second. Bleeds refresh the strongest effect. | **Harvest Echo** (`HarvestEcho`): Every third harvested ghost attack repeats against the same target after 0.18s at 100% damage. The repeat cannot echo again. |

## Draft weighting and scaling

Moon Scythe also has **Twin Moons** (`PowerEvolution.MoonScythe.TwinMoons`),
appended after the original 76 behaviors. It fires two simultaneous crescents
at -8/+8 degrees, each dealing 70% of normal damage (140% combined if both hit).
Return Flight applies its 50% return multiplier to each blade independently;
Moonwake applies to both. Each blade has its own once-per-enemy, per-pass hit
record. A complete volley must fit the shared projectile budget before firing.
The upgrade requires the owned power, is a single fixed choice, and uses no
additional power slot. No older catalog index or saved identity changes.

Ordinary choices first select an eligible category, then an entry. Before any power acquisition the target weights are weapon 45 / passive 55. With one or two powers they are weapon 20 / passive 30 / owned-power improvement 50. At three or more acquired powers they become weapon 10 / passive 30 / owned-power improvement 60. Unavailable categories are excluded and the remaining weights renormalize. Within the power group each eligible parent receives equal weight, so adding more named upgrades to one power does not monopolize the draft. Existing opening foundations and exact locked offers may occupy cards before this selection, so measured card shares can differ from these category weights.

The prior flat selection assigned a +5 weight advantage to weapon upgrades. The new design removes catalog-size bias through category/parent grouping and reduces the within-category weapon bonus to +2. Weapon upgrades still exist before any scroll. Scroll selection, its eligibility and existing character foundation offers are unchanged.

Owned behavioral upgrades cannot become additional rarity or repeat-rank offers. Existing shared passives keep their capability prerequisites: Grave Pact, Unfinished Business and Pack Bond require a summon source; Wild Growth requires a compatible Pan power. A base dodge makes the ordinary dodge passives useful immediately, while Glacial Trail specializations still require Glacial Trail.

Weapon damage upgrades remain attached to the basic-attack damage multiplier. Power damage must use the existing power scaling once; secondary hits must not apply it twice. This pass must be validated with direct weapon-versus-power comparisons rather than compensating for an assumed formula with a blanket nerf.

## Source-specific control and measured effect contracts

Utility upgrades mark their own damage source before dealing the controlling hit, so the first successful hit benefits immediately. Most independent utility upgrades grant +15% for the same duration as their control; summon control upgrades grant +20%. This includes damage over time attributed to that source. Another power, a basic attack, or a weapon passive cannot borrow that bonus. Target marks keep the strongest active payload per source; equal-strength hits refresh it, weaker hits cannot extend it, and a stronger replacement uses its own duration. Marks expire independently, freeze while paused and reset each run. Actor identity rather than a cached position keeps them valid through world rebasing. Marks are bounded to 384 targets/eight sources per target; combined evolution amplification is capped at +50%.

Ghosts now apply a summon-only 10% curse; Haunting raises it to 30% for 3s. Funeral Rites grants +20% to Funeral Rites and summons for 4s. Neither is a generic weapon amplifier. Hecate's Hex Dominion adds +20% only to independent powers and summons against hexed enemies. Bleeding tracks its contributing damage sources, so mixed weapon/power bleeding receives only the weighted source-specific benefit.

The weak repeat upgrades now provide meaningful sustained returns without increasing all parent damage: Storm Memory repeats every original strike for 30%, Storm Focus repeats all eight original storm targets for 30%, Resonant Pulse repeats every third pulse at 90% (30% sustained), Harrier and Charged Impact add 90% on every third hit (30% sustained). Stone Shards deals 30% to one extra target. Existing strong 35–50% echoes remain unchanged. Conditional returns still depend on surviving targets, positioning and status uptime.

Summon echoes/crossfire now repeat every third attack at full damage (33.3% sustained on the affected target); Captain's third-hit bonus is +100% (33.3% sustained). Legion/Veteran cleaves deal 90% to up to two extra victims every third attack, rewarding crowd positioning. Shield Wall grants +15% damage and 35% damage reduction within 240 distance; Last Stand grants +60% damage and 30% damage reduction below 50% Life. Haunting and each own-summon control benefit add within the source-specific 50% cap. Soul Rend/Barbed Arrow bleeding use 30%/25% attack damage per second, respectively.

## Verification

`ProjectRogue.Divinity.EvolutionCoverageAndStableLegacyCatalog` checks all 38 parents, 77 unique behavior IDs, ownership links, unchanged legacy positions, and Glacial Trail/Cinder Trail classification.

`ProjectRogue.Divinity.EvolutionOwnershipFixedEffectsAndChoiceControls` checks every new upgrade with and without its parent, source separation, fixed rarity, one-time acquisition, slot counts, lock/reroll/banish behavior, and incompatible shared passives.

`ProjectRogue.Divinity.EvolutionDraftShareAcrossCharactersAndBuilds` samples 240 deterministic drafts for each of four characters across no-power, six-power mixed, six-summon, two-power and three-power configurations (14,400 cards total). It reports actual shares, verifies all owned parents receive offers and checks the 20/30/50 to 10/30/60 transition while retaining both weapon and passive choices. Existing six-scroll acquisition and slot tests remain required.

`ProjectRogue.Divinity.EarlierSpecializationGatesAndPromotionCaps` covers level/rank boundaries, preserved mastery gates, mutual exclusion, Common/Legendary live multipliers, on-hit exceptions and independent talent damage isolation. `ProjectRogue.PowerEvolution.ClassicEffectsBoundsPauseRebaseAndScaling` verifies real direct-hit source isolation, mark refresh/expiry/pause/rebase/reset and the third-pulse 30% sustained payoff. `ProjectRogue.PowerEvolution.LightningForkAndSacredBoltRuntime` verifies all eight storm repeats and non-recursion. Ground/summon and Moon Scythe fixtures check exact damage and control on actual attacks.

The September 17 `Mastery-SiegeNative01.log` sample measured weapon/passive/power shares of **11.1/28.2/60.7%** with six mixed powers or six summon powers and **10.6/30.0/59.4%** at the three-power boundary, consistently across all four characters. The two-power sample was 23.8/26.1/50.1%; no-power was 45.1/54.9/0%. This verifies offer distribution, not encounter difficulty or player survival.

Runtime checks separately cover the actual damage, delayed casts, status triggers, summons, projectile returns, recursion limits and reset/rebase behavior. The coverage matrix is a gameplay contract; a passing catalog test alone does not establish that an effect works.



