# Halls of Torment ability research and Styx retrofit proposal

Later implementation note: `PowerEvolutions.md` defines the subsequently
approved three-improvement and Divine Spark route. Evolution deferrals and
undecided acquisition language below describe this research snapshot, not the
current progression contract. Source-game research is not altered by that
Styx-specific design decision.

Research snapshot: September 29, 2026; numerical policy revised September 30.
Status: design research and proposal only.
No gameplay, catalog, art, saves or achievement navigation has been changed by
this document. Implementation instructions are in [the companion prompt](AbilityRetrofitPrompt.md).

The reference catalog currently lists 27 abilities: 18 standard abilities, six
Bard abilities and three Boglands abilities. This log covers every listed
ability. Base behavior and named special-upgrade lists were recovered for 24;
three Bard records remain incomplete for those details. Ordinary trait effects
are documented for all 27, including those three Bard abilities. Enlightenment's
ordinary table has conflicting extra rows, recorded below. This is not a claim
that every current numerical value has been verified in a running copy of the
game. Most wiki pages were available through search indexing when direct access
returned an error. [Reference catalog](https://hot.fandom.com/wiki/Ability)

The useful design pattern is variation in trajectory, targeting, positioning,
attack phases and consequential tradeoffs. The proposed Styx work borrows these
patterns with original Greek presentation and its own balance. **Ordinary
Upgrades are now in scope; new Evolutions are deferred.** This is the user's
revised design direction. Existing Styx upgrades must continue to work. The
companion prompt contains ordinary upgrade coverage for every current power.

## Reading the source records

Halls of Torment separates ordinary ranked traits from special ability upgrades.
Its traits extend through I–X, with character-level thresholds in eight-level
steps and specialization choices at III, VI and X. Ability ranks III and VI
normally enable two special upgrade selections; additional access exists through
Sage and Signets. Available upgrade choices and selections allowed in a run are
different counts. The overview's statement of up to three choices is inconsistent
with individual pages listing four or more. [Traits](https://hot.fandom.com/wiki/Trait),
[ability rules](https://hot.fandom.com/wiki/Ability),
[official February 2025 announcement](https://store.steampowered.com/news/posts/?enddate=1738768369&feed=steam_community_announcements)

Each numbered record below paraphrases its linked ability page. The user has
approved verified source damage numbers as Common baselines with Styx rarity
scaling; [the numerical ledger](PowerNumericalBaselines.md) records values,
units, mappings and exceptions. The reference's character levels, equipment,
economy and late-rank doubling are not imported with those damage values.

## Ordinary traits to inform the current pass

This section records ordinary ranked choices, including specialization traits
at later ranks. They are not automatically major transformations. Halls of
Torment's naming differs from the proposed Styx categories: our **Upgrades**
include incremental stats and modest behavior changes; our future **Evolutions**
reshape the ability. Classify by the actual change, not the source heading.

The paths below are alternatives offered across ranks, not six simultaneous
bonuses granted whenever the ability levels. The linked tables show the source
rank schedules and late-rank doubling. Use the verified ordinary damage
increment before that doubling as the Common Styx value, then apply our rank
and rarity rules. Retain tradeoffs and meaningful units when borrowing a design.

| Reference ability | Ordinary trait paths and effects |
| --- | --- |
| [Phantom Needles](https://hot.fandom.com/wiki/Phantom_Needles) | Fire Rate: cadence; Sharpness: damage; Spin: critical damage; Puncture: Force/reach; Pinpoint: base critical chance; Power: base damage. |
| [Arcane Splinters](https://hot.fandom.com/wiki/Arcane_Splinters) | Charging: faster, smaller shots; Power: stronger hits with less Force; Focus: more reach, smaller area; Piercing: critical chance/damage; Fading: base Force and size; Split: added multistrike and area. |
| [Astronomer's Orbs](https://hot.fandom.com/wiki/Astronomer%27s_Orbs) | Speed: motion/reach; Roughness: base critical chance; Mass: damage for reach; Density: damage/critical bonus for size; Bodies: another orb; Material: base damage. |
| [Lightning Strikes](https://hot.fandom.com/wiki/Lightning_Strikes) | Conductivity: critical chance/area; Conversion: cadence; Intensity: damage/critical bonus for area; Charges: more strikes, weaker hits; Capacity: direct damage for effect chance; Repercussion: effect chance for direct damage. |
| [Flame Strike](https://hot.fandom.com/wiki/Flame_Strike) | Mighty: damage; Fury: cadence; Deadly: critical damage; Heated Up: status application; Flow: quicker charging; Overpowered: stronger charge payoff. Cooldown and charge growth remain distinct. |
| [Frost Avalanche](https://hot.fandom.com/wiki/Frost_Avalanche) | Frost: application; Impact: damage; Force: Force/reach/damage; Frequence: cadence; Attraction: more Force but less knockback; Waves: fractional wave-count progression. |
| [Hailstorm](https://hot.fandom.com/wiki/Hailstorm) | Ice: damage; Snow: radius; Cold: Frost application; Wind: satellite speed/Force; Eyes: fractional satellite count; Updraft: base Frost chance and impact/spike damage. |
| [Ring Blades](https://hot.fandom.com/wiki/Ring_Blades) | Ripping: critical chance; Big: blade size/damage; Strong: damage/spread; Fast: cadence/spread; Cruel: base damage/critical bonus; Reaching: Force. |
| [Transfixion](https://hot.fandom.com/wiki/Transfixion) | Spread: multistrike/area; Cadence: speed; Effectiveness: status chance; Accuracy: critical chance/damage; Deadliness: base damage/reach; Potency: on-critical status chance, not critical-hit chance. Values are supplied by the consolidated trait table; the individual page's trait section is incomplete. |
| [Dragon's Breath](https://hot.fandom.com/wiki/Dragon%27s_Breath) | Coverage: quantity/area; Reach: Force/area; Flammability: Burn chance; Recovery: cadence; Agony: more base speed, less damage; Incineration: more base damage, less Burn chance. |
| [Radiant Aura](https://hot.fandom.com/wiki/Radiant_Aura) | Focus: damage for radius; Blessing: damage/cadence/radius; Strength: radius/stack budget; Force: damage/knockback; Haste: cadence for damage; Might: base damage. |
| [Clay Golem](https://hot.fandom.com/wiki/Clay_Golem) | Inertia: roll duration; Acceleration: attack/movement speeds; Adjustment: critical chance; Power: damage; Devastation: stronger, wider melee with shorter rolls; Inexorable: roll frequency/duration/movement. |
| [Meteor Strike](https://hot.fandom.com/wiki/Meteor_Strike) | Blast: radius; Impact: damage; Frequency: cadence; Heat: critical chance; Fusion: fewer heavier, larger impacts; Shower: more numerous, weaker, smaller impacts. |
| [Kugelblitz](https://hot.fandom.com/wiki/Kugelblitz) | Capacity: cadence; Current: base damage; Voltage: Spark application; Discharge: radius; Peak: orb speed; Resistance: longer lifetime with slower travel. |
| [Arcane Rift](https://hot.fandom.com/wiki/Arcane_Rift) | Blast: radius/damage; Concentrate: damage/critical chance for radius; Frequency: more rifts, less damage; Occurrence: cast cadence; Bloat: larger, weaker blasts; Scatter: another smaller rift. |
| [Spirit Warrior](https://hot.fandom.com/wiki/Spirit_Warrior) | Strength: damage; Cunning: critical chance; Ruthless: critical damage; Coverage: area/reach; Dashing: dash damage/area; Swift: base attack rate. Reach also affects rejoining distance. |
| [Morning Star](https://hot.fandom.com/wiki/Morning_Star) | Weight: base Force; Spikes: base damage; Multistar: fractional multistrike; Handle: base swing rate; Chain: reach/angle; Enchantment: combined damage, Force, cadence and multistrike. |
| [Spectral Fists](https://hot.fandom.com/wiki/Spectral_Fists) | Power: damage; Force: Force; Size: reach/area; Precision: critical chance/damage; Adaptation: speed/count bonuses converted to damage; Conversion: fist base damage at other powers' expense. |
| [Confetti Cannon](https://hot.fandom.com/wiki/Confetti_Cannon) | Crit Chance: base chance; Range: reach; Damage: damage for reach; Area: radius; Base Crit Bonus: base critical damage; Base Damage: base hit strength. |
| [Kick Bass](https://hot.fandom.com/wiki/Kick_Bass) | Damage: hit strength; Force: displacement; Range: reach for damage; Area: coverage for Force; Knockback: base displacement; Crit Chance: base critical chance. |
| [Killer Riff](https://hot.fandom.com/wiki/Killer_Riff) | Damage: hit strength; Range: reach; Crit Bonus: critical damage; Force: Force; Crit Chance: base chance; Projectiles: fractional count, with an unusually small printed increment that needs verification. |
| [Mosh Pit](https://hot.fandom.com/wiki/Trait#Mosh_Pit) | Damage; Shockwave Area; Crit Chance; Effect Chance; Power: base damage/critical bonus; Close Up: stronger attacks with shorter reach. |
| [Pyrotechnics](https://hot.fandom.com/wiki/Trait#Pyrotechnics) | Range; Damage; Area radius; Crit Bonus; Crit Chance: base probability; Effect Chance: base application probability. |
| [Wall of Death](https://hot.fandom.com/wiki/Trait#Wall_of_Death) | Crit Chance; Affliction/Fragile: opposing status tradeoffs; Damage; Range/High Damage: reach versus strength. |
| [Enlightenment](https://hot.fandom.com/wiki/Enlightenment) | Extended Awareness: reach; Spiritual Power: Force; Divine Wrath: damage; Radiant Presence: angle; Manifold Wisdom: damage/Force; Swift Revelation: base cadence. The table additionally lists Mastery and Damage rows; see the source discrepancy below. |
| [Prismatic Cascade](https://hot.fandom.com/wiki/Prismatic_Cascade) | Arcane Might: damage; Elemental Harmony: application; Mystical Velocity: cadence; Resonant Field: radius; Primal Potency: effect strength; Cascade Mastery: fractional bounce count. |
| [Undergrowth](https://hot.fandom.com/wiki/Undergrowth) | Pain: damage; Decay: application; Spread: radius; Growth: cadence; Lingering: lifetime; Multiply: fractional spawn count. |

Useful examples include Dragon's Breath's Recovery (+10% attack speed), Orbs'
Bodies (+1 orb), Ring Blades' Big (+10% size and +15% damage), and Undergrowth's
Lingering (+1 second) versus Multiply (+0.3 base spawns). These are different
forms of ordinary progression, not all Evolutions. Sources are their linked
individual tables above.

Enlightenment currently has eight printed rows rather than a clean six-path
table: Mastery combines damage/Force with cadence, while Damage appears at
VIII. Preserve this discrepancy instead of asserting an exact canonical rank
schedule. Prismatic Cascade's Primal Potency is described as global effect
strength; a Styx adaptation should explicitly be parent-specific unless a
shared passive is deliberately designed. [Enlightenment](https://hot.fandom.com/wiki/Enlightenment),
[Prismatic Cascade](https://hot.fandom.com/wiki/Prismatic_Cascade)

Do not confuse relative chance bonuses with added percentage points. Fractional
multistrike/count uses accumulation in the documented stat model; it is not
automatically a random extra-shot chance. Force affects different components on
different abilities. Translate these into explicit Styx stats rather than
adding an ambiguous universal Force bonus. [Stat definitions](https://hot.fandom.com/wiki/Stats)

For ordinary availability, the consolidated tables remain the reference for
Transfixion and the three incomplete Bard special-upgrade records. Their known
ordinary traits can inform current work without inventing missing base behavior
or special upgrades. [Trait tables](https://hot.fandom.com/wiki/Trait)

The [numerical baseline document](PowerNumericalBaselines.md) supplements this
effect summary with raw hit/pulse/contact values and numerical ordinary damage
increments for all 27 source records, marking missing values rather than
inventing them. It also specifies the existing 1.00 / 1.20 / 1.45 / 1.75 / 2.10
Styx rarity factors and exact scaling examples. These are approved starting
values for implementation, not measured balance results.

## Standard abilities

### 1 Phantom Needles

Rapid physical needles choose nearby targets. Piercing and lifetime determine
their reach; multistrike increases firing frequency.

- **Phantom Split:** a critical impact produces two smaller needles using the remaining hit allowance; also adds base damage.
- **Phantom Rift:** expired needles produce magic explosions whose strength benefits from unused piercing and offensive scaling.
- **Phantom Fetters:** needles apply Slow with declining repeated application chance; Slow stacks improve needle critical chance.
- Trait axes: cadence, damage, critical damage, Force/range; special choices improve base critical chance or base damage.

The exact Rift formula is not fully specified. [Source](https://hot.fandom.com/wiki/Phantom_Needles)

### 2 Arcane Splinters

Magic fragments fan upward and downward, travel, then linger as hazards. Their
damage normally declines with age.

- **Arcane Unrest:** keeps fragments moving and reverses their damage decay into growth.
- **Arcane Shivers:** fewer initial fragments split into smaller fragments later.
- **Arcane Elements:** adds elemental types and status application.
- Trait axes trade size, range and Force against speed, damage and critical scaling; special choices add size/Force or multistrike/area.

Prose describes eight initial fragments; the table describes five per emitter.
Do not resolve this contradiction by guessing. [Source](https://hot.fandom.com/wiki/Arcane_Splinters)

### 3 Astronomer's Orbs

Persistent physical orbs circle the player and damage through contact. They use
both summon and projectile properties; movement bonuses affect orbital speed.

- **Inner Orbit:** adds a counter-rotating orbit.
- **Electrified Orbs:** adds lightning and Electrify behavior influenced by movement bonuses.
- **Orbital Shift:** changes the original orbit into an eccentric path, with distance-dependent damage.
- Trait axes: orbital speed, range, critical chance, damage and size, including range/area tradeoffs; special choices add an orb or base damage.

The page disagrees about the starting count: three in prose, five in its table.
Electrify scaling has exclusions for generic chance and flat movement additions.
[Source](https://hot.fandom.com/wiki/Astronomer%27s_Orbs)

### 4 Lightning Strikes

Lightning selects enemies, applies Spark and stuns around impacts.

- **Electrifying Strikes:** stunned targets can receive Electrify.
- **Explosive Strikes:** critical strikes create fire explosions based on strike damage.
- **Concentrated Strikes:** prioritizes high-health enemies and nearby targets, with extra damage from elemental stacks.
- Trait axes: critical chance, area, speed, damage and multistrike. Special choices exchange base damage against status application.

Quest labels sometimes use singular upgrade names. This log follows the upgrade
table. [Source](https://hot.fandom.com/wiki/Lightning_Strikes)

### 5 Flame Strike

A close-range strike selects the nearest enemy. Waiting without triggering
builds offensive charge; the eventual hit can apply Burn.

- **Blazing Emberfall:** a surrounding wave distributes Burn rather than direct hit damage; waiting strengthens it.
- **Scattered Sparks:** hitting burning enemies creates an explosion and displacement, influenced by Burn stacks and triggering damage.
- **Frost Strike:** changes the ability and related upgrades into an ice version.
- Trait axes: damage, cadence, critical damage and effect chance; special choices shorten charge time or increase the charge multiplier.

Exact conversion exceptions need an in-game check.
[Source](https://hot.fandom.com/wiki/Flame_Strike)

### 6 Frost Avalanche

Four diagonal emitters send out moving ice attacks with knockback and Frost
application. Multistrike is evaluated per emitter.

- **Quick Freeze:** leaves slowing, freezing patches behind the moving attack.
- **Debris Avalanche:** launches additional projectiles during travel.
- **Static Ice:** adds lightning classification and Electrify application.
- Trait axes: status chance, damage, Force, range and cadence; special choices trade knockback for Force or add waves.

The quest table calls Static Ice “Static Frost”; these are not two separate
upgrades. [Source](https://hot.fandom.com/wiki/Frost_Avalanche)

### 7 Hailstorm

Ice satellites grow while the player moves. Stopping releases them as impacts;
developer notes also describe a timed automatic release.

- **Hailstorm Spikes:** moving satellites deposit spikes; production weakens until an impact resets it.
- **Hailstorm Vortex:** movement produces freezing pulls that similarly lose strength until release.
- **Frozen Fire:** adds Burn to Frost applications and converts damage to Fire.
- Trait axes: damage, area, Frost chance, speed and Force; special choices increase satellite count or impact/status strength.

The wiki introduction omits timed release and contains an inconsistent unlock
reward. [Ability source](https://hot.fandom.com/wiki/Hailstorm),
[developer changelog](https://steamcommunity.com/app/2218750/discussions/0/758394165818106534/)

### 8 Ring Blades

Alternating blades follow sweeping boomerang paths past the player. Multistrike
increases frequency. Despite their appearance, they have a Melee property.

- **Crippling Blades:** adds blades with Slow application.
- **Piercing Blades:** adds unblockable magic blades with Fragile application.
- **Cyclone:** changes the trajectory into prolonged circular travel.
- Trait axes: critical chance, blade size, damage, attack speed and cone coverage; special choices improve damage/critical bonus or Force.

This is a trajectory reference, not justification for making Styx's return
upgrade free. [Source](https://hot.fandom.com/wiki/Ring_Blades)

### 9 Transfixion

Forward magic projectiles pierce enemies, lose damage across successive hits and
can apply Fragile.

- **Crippling Cuts:** rear attacks with Slow.
- **Infected Tips:** rear attacks with Decay; associated with Boglands.
- **Painful Incision:** rear attacks with Affliction.
- **Amputation:** rear attacks and a damage benefit associated with target debuff stacks.
- Trait axes: coverage, frequency, status application, critical scaling, range and base damage.

Four upgrades are documented. The page disagrees about damage retention and
Fragile chance, and Amputation's exact scope is unclear. Preserve these gaps.
[Source](https://hot.fandom.com/wiki/Transfixion)

### 10 Dragon's Breath

A fire wave travels in the facing direction and applies Burn.

- **Heat Blast:** adds Physical classification, displacement and greater direct damage.
- **Stream of Fire:** changes separate waves into a sustained emission pattern.
- **Refined Flame:** successive hit milestones improve Burn damage while reducing base attack speed; the strongest flame determines Burn damage.
- Trait axes: coverage, range/lifetime, Burn chance and frequency. Special choices exchange direct damage against speed or Burn chance.

Force affects wave lifetime, not simply casting frequency.
[Source](https://hot.fandom.com/wiki/Dragon%27s_Breath)

### 11 Radiant Aura

Periodic magic pulses distribute a damage budget across affected enemies.

- **Punitive Light:** adds a pulse distributing Fragile and Affliction with fixed application chance.
- **Sacred Flame:** adds a fire pulse distributing a pool of Burn stacks.
- **Echoing Light:** targets can relay received damage to neighbors.
- Trait axes: pulse damage, frequency, area, knockback and stack budget, including smaller-area/stronger-damage tradeoffs. Special choices favor cadence or heavier pulses.

Total Stacks does not increase Punitive Light. Preserve the distinction between
a shared damage budget and identical full damage on every target.
[Source](https://hot.fandom.com/wiki/Radiant_Aura)

### 12 Clay Golem

A physical summon alternates melee cleaves with rolling attacks. Roll damage
grows during travel.

- **Magma Fists:** fire/Burn melee with better reach and attack speed.
- **Ferrite Infusion:** movement emits electrifying shockwaves.
- **Double Trouble:** adds a golem.
- **Earthen Trails:** Earth/Decay melee and trailing ground effects, with damage and movement bonuses.
- Trait axes: roll duration, movement, attack speed, critical chance and damage; special choices exchange roll duration, cooldown, area and base damage.

The prose and tables substantially disagree about base roll timing and damage
growth. Use the attack-mode distinction, not those disputed numbers.
[Source](https://hot.fandom.com/wiki/Clay_Golem)

### 13 Meteor Strike

Arcing projectiles land in a distance band and create fire explosions.

- **Burning Craters:** persistent fire at impact sites.
- **Scattered Debris:** smaller secondary projectiles; area scaling also affects their number.
- **Fireball:** changes the attack into a traveling projectile with damage along its path and a terminal explosion.
- **Earthen Impact:** Earth classification and Decay at impacts.
- Trait axes: blast size, damage, cadence and critical chance. Special choices exchange projectile count against radius and damage.

Initial projectile count conflicts between prose and table.
[Source](https://hot.fandom.com/wiki/Meteor_Strike)

### 14 Kugelblitz

A slow lightning orb travels toward a selected enemy and repeatedly pulses along
its route.

- **Static Attraction:** targets bend the orb's path.
- **High Voltage:** adds mobile chain-lightning attacks.
- **Final Discharge:** trades reach for a terminal electrifying burst.
- Trait axes: frequency, damage, status chance and pulse radius; Resistance exchanges speed for lifetime and Peak improves the ability's movement.

Distinguish orb speed from player movement speed. The 2025 notes removed the
latter dependency; a subsequent fix explicitly restored Peak's effect on the
ability. Do not call that trait broken on the basis of the earlier note.
[Ability source](https://hot.fandom.com/wiki/Kugelblitz),
[official update feed](https://steamcommunity.com/app/2218750/allnews/)

### 15 Arcane Rift

Nearby magic mines detonate at expiry, with a stronger detonation when touched
by the player.

- **Rift Splinters:** impact projectiles.
- **Wandering Rifts:** moving mines approach the player and can collide with enemies.
- **Elemental Rift Fire, Ice, Lightning and Earth:** respective type conversions/additions; do not infer undocumented status chances.
- Trait axes: blast, concentration, amount and occurrence, with damage/area/count tradeoffs. Special choices enlarge blasts or increase mine count.

Elemental Rings have special interactions when Rift is a main weapon. That is
external equipment behavior, not a Styx acquisition rule.
[Source](https://hot.fandom.com/wiki/Arcane_Rift)

### 16 Spirit Warrior

A magic melee summon holds ground, then dashes toward the player when separated.
Range affects the separation threshold.

- **Dash Impact:** a damaging, slowing shockwave follows the dash.
- **Spirit Orbs:** independent orbiting contact attacks.
- **Spirit Needles:** independent projectile attacks.
- Trait axes: damage, critical chance/damage, reach and area; special choices improve dash impact or attack cadence.

The quest table still mentions historical Twin Warriors; the upgrade table now
lists Spirit Orbs. Do not present both as verified current choices.
[Source](https://hot.fandom.com/wiki/Spirit_Warrior)

### 17 Morning Star

A chained physical ball sweeps a figure-eight. Force contributes to its damage;
the attack has both Projectile and Melee properties.

- **Spiked Chain:** the connecting chain also damages and slows.
- **Unleashed Stars:** ball hits can launch loose bouncing stars.
- **Butterfly Swing:** two balls follow a butterfly pattern.
- Trait axes: Force, base damage, count and frequency; special choices extend the chain/angle or improve multiple offensive properties.

The damaging head and optional damaging chain are different collision shapes.
[Source](https://hot.fandom.com/wiki/Morning_Star)

### 18 Spectral Fists

Facing-directed magic fists apply knockback. Ordinary attack-speed and
multistrike bonuses initially do not improve cadence or count.

- **Ground Pound:** ground shockwaves between punches.
- **Spectral Clutch:** a grasp targets a strong nearby enemy and slows it.
- **Consecutive Punches:** enables speed/count scaling, with the major drawback of disabling the main weapon unless the fists are that weapon.
- Trait axes: damage, Force, area, reach and critical scaling. Adaptation converts some speed/count bonuses to damage; Conversion increases fist base damage at other abilities' expense.

The weapon-disabling drawback is inappropriate for Styx's weapon contract.
[Source](https://hot.fandom.com/wiki/Spectral_Fists)

## Bard abilities

These are a separate pool with attacks synchronized to authored musical cues;
they are not verified one-to-one replacements for the standard eighteen. The
Bard's Mark provides an exception allowing other characters a starting Bard
ability. Styx should borrow cadence and geometry without importing music
dependencies, a free starting power or the Bard pool restriction.
[Developer explanation](https://news.xbox.com/en-us/2025/10/30/how-the-bard-found-his-way-into-halls-of-torment/)

### 19 Confetti Cannon

Magic projectiles follow a rotating sequence of firing directions.

- **Amount:** additional directions.
- **Element Ice:** ice and Frost.
- **Element Lightning:** lightning and Spark.
- **Full Circle:** a complete radial discharge follows the directional sequence, with more damage.
- Trait axes: critical chance, range, damage/range tradeoff, radius, critical bonus and base damage.

The wiki misspells some prefixes as “Confetti Canon.” Exact orientation relative
to player facing needs confirmation. [Source](https://hot.fandom.com/wiki/Confetti_Cannon)

### 20 Kick Bass

Physical sound waves emit in musical patterns and push nearby enemies outward.

- **Amount:** more simultaneous emissions.
- **Element Fire:** fire and Burn.
- **Element Ice:** ice and Frost.
- **Inner Circle:** a central attack with stun.
- Trait axes: damage, Force, range, radius, knockback and critical chance, with damage/range and area/Force tradeoffs.

Base displacement is distinct from the upgrade's added central stun.
[Source](https://hot.fandom.com/wiki/Kick_Bass)

### 21 Killer Riff

Rapid physical projectiles select nearby enemies and follow musical patterns.
They pierce, with diminishing damage after successive hits.

- **Sonic Boom:** disappearance explosions.
- **Element Fire, Ice and Lightning:** corresponding types and status effects.
- **Split Harmony:** projectiles divide at a musical cue.
- Trait axes: damage, range, critical bonus, Force, base critical chance and projectile count.

The wiki's unusually small count increment needs verification before numerical
reuse. [Source](https://hot.fandom.com/wiki/Killer_Riff)

### 22 Mosh Pit

**Incomplete record.** Confirmed tags are Physical, Summon and Melee. Documented
traits affect damage, shockwave area, critical chance, effect chance and a
damage/range tradeoff. Exact base targeting, summon movement and named special
upgrades were not recoverable from the accessible sources. Do not infer them
from the title or tags. [Trait evidence](https://hot.fandom.com/wiki/Trait)

### 23 Pyrotechnics

**Incomplete record.** Confirmed tags are Fire, Burn and Area. Trait axes are
range, damage, radius, critical bonus, base critical chance and effect chance.
Exact placement, targeting and named special upgrades remain unverified.
[Trait evidence](https://hot.fandom.com/wiki/Trait)

### 24 Wall of Death

**Incomplete record.** Confirmed tags are Magic, Melee and Summon. Traits trade
Affliction against Fragile and reach against damage, alongside critical chance.
Exact formation, movement and named special upgrades remain unverified. Do not
assume it resembles Styx's enemy shield walls.
[Trait evidence](https://hot.fandom.com/wiki/Trait)

The expansion announcement describes two core upgrades plus at least one status
upgrade per Bard ability. Therefore missing entries above are research gaps,
not evidence that these abilities have no upgrades.
[Official announcement](https://steamcommunity.com/games/2218750/announcements/detail/543372164837936875)

## Boglands abilities

### 25 Enlightenment

A rotating gyroscope releases magic waves with substantial knockback. It cannot
critically hit even through base critical bonuses.

- **Shining Embrance:** an additional wave and damage-linked healing; spelling follows the source.
- **Shielding Light:** another wave and more Force.
- **Blinding Blessing:** doubles wave count.
- **Luminous Power:** another wave and projectile destruction.
- Trait axes: damage, range, Force, angle and cadence.

Trait unlock/rank tables contain inconsistencies. Healing conversion needs
verification and should not be imported into Styx's scarce-healing balance.
[Source](https://hot.fandom.com/wiki/Enlightenment)

### 26 Prismatic Cascade

Elemental magic spheres bounce between enemies and can change element between
bounces.

- **Fire:** cascade explosions.
- **Earth:** cascade spikes.
- **Ice:** pulling vortices.
- **Lightning:** chain lightning.
- Each listed upgrade increases cascade trigger chance. Trait axes improve damage, status chance, cadence, radius, effect strength and bounce count.

The Ice/Lightning cross-trigger wording is inconsistent. Launch material calls
this Elemental Cascade; the wiki uses Prismatic Cascade. Verify the current
display name before using it as a precise reference.
[Ability source](https://hot.fandom.com/wiki/Prismatic_Cascade),
[launch announcement](https://steamcommunity.com/games/2218750/announcements/detail/543372164837936875)

### 27 Undergrowth

Summoned physical vines grow into damaging territory, gain strength as they
enlarge, apply Decay and eventually wither.

- **Crown of Thorns:** vines grow toward each other.
- **Deeply Rooted:** regeneration affects growth speed.
- **Strong Growth:** greater strength and lifespan.
- **Flying Thorns:** withering plants release projectiles.
- Trait axes: damage, Decay chance, radius, growth cadence, duration and count.

A footnote associates maximum-health gain with Strong Growth; treat that as
unconfirmed. Neither healing-driven growth nor permanent health farming belongs
in the proposed Styx base redesign.
[Source](https://hot.fandom.com/wiki/Undergrowth)

## Announced future material

The developer's September 28, 2026 Archives preview still describes preparation
for launch, with a release-date announcement to follow. Keep this separate from
the 27-ability wiki snapshot. Announced additions are **Judging Light** (Judgement
and execution), **Shields of Vengeance** (defensive retaliation/displacement) and
**Blood Rite** (health sacrifice/recovery). Further upgrades for existing abilities
are also planned. Their complete shipped upgrade lists are not available here;
none is an implementation requirement for this pass.
[Official developer news and dated Archives previews](https://steamcommunity.com/app/2218750/allnews/)

## Current Styx findings

The authoritative classification in `Source/ProjectRogue/RoguePowerRules.cpp`
currently contains **38 independent powers**. Older mastery documentation says
39 because Glacial Trail later became a passive. Preserve its mastery and save
identities; do not reintroduce it as an independent power to match the old count.

Code inspected: `RoguePowerRules.cpp`, `RoguePowerCatalog.cpp`,
`RogueDivinity.cpp`, `RogueMasteryPowers.cpp`, `RogueWeaponPowers.cpp`,
`RoguePowerEvolution.cpp`, `RogueQuestCanvas.cpp` and `RogueQuests.h`.

- Tidal Wave currently pulses at the nearest enemy every nominal four seconds;
  it does not simulate a traveling wave body. Ebb repeats its anchored impact;
  Crest adds displacement and source vulnerability.
- Pestilent Bloom places a stationary patch ahead of the player, normally for
  four seconds at five-second intervals, with half-second damage checks.
  Contagion requires deaths inside a bloom; Wither requires hits inside one.
- Searing Brand currently applies a direct fire hit and Burn to a surviving
  target after a critical basic hit, using its own nominal two-second cooldown.
  Kindled Burst and Lingering Brand are already implemented upgrades.
- Quest navigation places Chapter I before the characters. It uses a fixed
  seven-entry array, positional keyboard cycling and single-digit category
  parsing. Expansion requires more than moving labels around.

## Proposed adaptation map

This table is design judgment, not a description of Halls of Torment or work
already implemented. Every source ability has a disposition. Existing Styx
identities take priority over matching every source feature literally.

| Reference | Proposed Styx destination | Base behavior decision |
| --- | --- | --- |
| Phantom Needles | WildHunt | Make individual arrows acquire targets during a short volley; keep its existing basic-attack trigger and bounce identity. |
| Arcane Splinters | DivineReprisal | Give the two sacred bolts readable forward travel and a short lingering phase; keep the fourth-attack trigger and Crossfire's distinct-target aiming upgrade. |
| Astronomer's Orbs | StoneWard | Already fills contact-orbit role. Preserve clockwise speed, two/four/six stones by rank, Wild Concord's extra stone and repeat contacts; no player-speed scaling. |
| Lightning Strikes | Thunderbolt, OlympianTempest | Preserve bolt/storm roles; improve target distribution and distinguish a single strike from a sequence. |
| Flame Strike | SearingBrand | Build visible, bounded heat while ready; spend it on a critical-triggered fire strike with distinct release and impact. |
| Frost Avalanche | FrozenSpikes | Use a short, visible advancing sequence of ice eruptions toward a target; retain captured ground and existing eruption upgrades. |
| Hailstorm | EternalWinter | Orbit growing ice, then release an aimed cluster on stopping or timeout. Keep the movement choice without requiring immobility. |
| Ring Blades | MoonScythe | Keep existing flat spin, travel, moving-player return upgrade and simultaneous multishot. |
| Transfixion | Riptide | Give the fifth-attack proc a narrow piercing water-lance lane, distinct from the broad Tidal Wave. |
| Dragon's Breath | EmberFan, TidalWave | Travel is the reference. Fire remains a short broad fan; water becomes a distinct advancing crest ending in its target-area impact. |
| Radiant Aura | SacredGround | Keep sanctuary territory and pulse cadence; budget pulse damage intentionally against crowd size and preserve existing healing. |
| Clay Golem | New proposed ClayGuardian | A distinct Pan summon alternating deliberate melee and a committed rolling attack; append only if its measured role is not already covered by Grave Captain. |
| Meteor Strike | Deluge | Retain water identity through a brief targeted rain salvo with separate landings, rather than another uniform pulse. No added healing. |
| Kugelblitz | StaticField | A slow moving storm core carries the field; preserve pulse ownership, Perimeter geometry and existing Echo behavior. |
| Arcane Rift | StolenTime | Place time rifts with a short arming phase, ordinary expiry and optional player-touch early release; retain cooldown benefit and slow identity. |
| Spirit Warrior | AsphodelLegion, GraveCaptain | Improve deliberate hold/advance/rejoin behavior where needed; retain present melee and command identities. No automatic new dash damage. |
| Morning Star | New proposed ChainedStar | A physical figure-eight weapon head on a visible chain. The chain is non-damaging in this base pass. |
| Spectral Fists | Retaliation | Show a spectral counterstrike; keep incoming-damage triggers. Its current callback has no attacker, so unavailable or dead sources must retain a player-centered fallback. Never disable the weapon. |
| Confetti Cannon | BloodNova | Use phased petal-like emission for the existing outward bleeding burst, preserving its footprint and damage budget. No rhythm-system dependency. |
| Kick Bass | Undertow | Outward wave-front displacement; preserve boss, elite, shield-formation and terrain restrictions. Never turn it back into a pull. |
| Killer Riff | WildHunt, IonSparks | Use readable rapid volleys and target-to-target travel. Modest count/path changes can be ordinary Upgrades; independent secondary attack engines belong in future Evolutions. |
| Mosh Pit | Summon comparison backlog | No behavior claim or forced conversion until missing source details are verified. |
| Pyrotechnics | Fire presentation backlog | No invented upgrade list. Ember Fan and Cinder Trail remain the relevant fire roles. |
| Wall of Death | Formation comparison backlog | No import based only on its name. Keep allied summons and enemy formations distinct. |
| Enlightenment | SacredGround, GraniteRing | Borrow legible phased wave motion, not healing conversion or free projectile deletion. Granite Ring keeps its expansion/return geometry. |
| Prismatic Cascade | IonSparks | Show the existing lightning proc as a traveling target-to-target spark; keep its element and existing Fork upgrade. Multi-element cascade transformations are future Evolution material. |
| Undergrowth | PestilentBloom | A targeted seed visibly roots, grows, attacks through its living footprint and withers. Growth changes real coverage, not just tint. |

## Preserve or refine the remaining Styx roles

The following roles are deliberately retained rather than replaced with
superficially similar imported attacks. Together, the two tables account for
all thirty-eight independent IDs, with some entries repeated for context.

| Existing IDs | Decision |
| --- | --- |
| WrathOfAres, FuneralRites | Retain their distinct death-triggered bursts and anti-recursion rules. |
| FrostNova | Retain immediate nearby cold control; keep it distinct from advancing ice and delayed hail. |
| UnbrokenOath | Retain conditional defensive rescue and its recovery limits. |
| AsphodelLegion, GraveCaptain | Tactical refinement only, as mapped above; do not replace them with a golem. |
| ShadesOfStyx, OssuaryArchers | Preserve phasing/curse ghosts and ranged bone archers. |
| SoulHarvest, ArmyOfForgotten, ProcessionOfStyx | Preserve soul economy, veterans and ghost procession identities. |
| AlphaPack | Preserve pursuing wolves and pack behavior. |
| BirdSwarm | Preserve the approved flock presentation and pulse identity; audit whether readable bird dives can match those existing damage events. |
| Thornlash | Preserve independent targets, visible origin-to-target growth and real branching paths. |
| CinderTrail | Preserve distance-based fire placement and shared overlap damage timing. |
| FaultLine | Preserve its advancing fissure, visible lava core and once-per-pass damage. |

Asphodel Legion, Grave Captain and Cinder Trail appear in both tables because
their source comparison is useful while their gameplay role remains preserved.
Count unique IDs, not table occurrences.

## Current Upgrades and future Evolutions

Implement the companion prompt's ordinary upgrade matrix now. It covers all
38 independent powers with appropriate cadence, delivery, coverage, duration,
status, summon and modest tactical choices. Reuse established effects and IDs
instead of adding duplicate offers. The source's special-upgrade heading does
not itself determine our classification: an extra projectile may be an ordinary
Upgrade even when the reference game labels it a special upgrade.

Keep major transformation designs in a separate Evolution backlog: new attack
patterns, conversions that materially change role, or major new summon modes
with a strong visual payoff. Do not put every appealing effect into the base
power, and do not defer ordinary variety merely because it has visible behavior.

For each future Evolution, record the parent ID, transformation, prerequisites,
mutually exclusive alternatives, drawback, damage budget, status/Echo rules,
art need and test cases. Do not implement new Evolution offers, unlock quests,
achievements or placeholder cards now. Its future acquisition method is not
defined here and must not consume the six Power Scroll opportunities.

Existing upgrades are a separate compatibility obligation: retain their IDs,
ownership conditions, saved unlocks, effects and meaningful tradeoffs. If a new
delivery shape changes where an effect applies, specify the mapping explicitly
and test it before calling the base redesign complete.

## Unresolved research

The three Bard special-upgrade lists and detailed base behaviors need a current
in-game or authoritative published reference. Other unresolved points are marked
at their records. The Archives is announced material. Exact damage, trait ranks
and status formulas that conflict between sources are not certified here.
These gaps do not block the well-sourced base proposals, but they do block claims
of a complete verified transcription or exact one-to-one reproduction.
