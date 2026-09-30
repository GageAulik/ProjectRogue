# Combat pacing and manual aiming

## Current enemy contact rules — 0.21.3

All enemy kinds on both expeditions can strike immediately when a valid target
enters close range and their independent contact cooldown is ready. A special
cast, ranged release or recovery does not prevent the hit, and contact does not
cancel or delay the other ability. Damage, terrain checks, dodge protection and
repeat cooldowns remain in force; overlap never deals damage every frame.

Released hostile shots own their captured flight and damage. Source death,
interruption and later casts no longer remove them. Normal impact, lifetime,
terrain and range rules still end shots; run reset and victory cleanup remove
remaining hazards. Clean ground indicators retain only their boundary, interior
and cast-progress fill, matching the actual release and active damage window.

The dodge section below reflects the current rules. The remaining sections retain historical implementation notes; later changes are documented in MobilityMilestone.md, SiegeMilestone.md and ScarcityMilestone.md. Current healing values are in ScarcityHealing.md: level-ups never heal, other repeatable recovery is small and bounded, and hearts retain their 15% Maximum Life restoration with existing modifiers.

## Dodge charges

Every character begins a run with one dodge charge. Base recharge is six seconds, with a 3.5-second minimum after bonuses. There is no separate stamina gate or additional fixed cooldown. Menus freeze recovery. Character cards read the capacity from the hero's gameplay definition rather than a separate fixed label.

RogueMovementBalance::DodgeRecharge supplies the current recovery calculation. More Stamina improves recharge with diminishing returns; dodge recharge bonuses add together. Power cooldown bonuses do not affect dodge recharge. Earned fractional progress survives stat changes. The stamina meter is a derived display: `MaxStamina × (ready charges + current recharge fraction) / capacity`.

`GetDodgeCharges`, `GetMaxDodgeCharges`, `GetDodgeRechargeDuration`, `GetDodgeRechargeRemaining` and `GetDodgeRechargeProgress` expose the authoritative state. Resetting a run restores the single charge. Hoplite rolls, Hecate blinks, Atalanta uses Swift Step, and Keiana lunges; all share the charge system.

## Aim and movement

Press **B** while walking or fighting to toggle between automatic targeting and cursor aiming. Manual aim projects the mouse ray onto the hero's world plane. Keyboard movement remains independent, and the chosen aiming mode survives pause, gift, inventory and sanctuary menus. Menus show the cursor; returning to manual play keeps it visible. Invalid projection preserves the last valid direction. The stored direction needs no adjustment during world rebasing.

Normal movement uses a central 0.90 multiplier after character, talent and power bonuses. `GetEffectiveMoveSpeed` also includes the current slow. Raw stat tables retain their existing values. Dodge travel speed is unaffected by this walking reduction.

## Independent melee strikes

Spear and Sword divide their weapon attack interval by `ProjectileCount`, clamped to 1–11. There are no queued or immediate follow-up strikes. A two-second effective base interval becomes 2, 1 and approximately 0.667 seconds with one, two and three attacks. Ranged weapons retain simultaneous multishot and their previous firing interval. `ApplyWeaponProfile` applies the melee division exactly once; callers must not divide its result again.

Each melee strike has its own short, movement-friendly anticipation and release. Dodge cancels a pending release, death stops attacks, and choice menus freeze the timer. A stalled frame cannot release a banked burst. Existing primary-volley hooks fire once per independent strike; each struck enemy gets one normal primary-hit event and one direct damage record.

Both weapons start at 180-unit reach. Sword uses a 130-degree forward arc, with 0.90 damage and 0.85 interval weapon multipliers. The wolf carries and swings its sword rather than firing it. Primary attack range and area increase reach and width/arc; chain-jump distance and projectile speed never silently change melee geometry. Pierce adds full-damage victims, and chain count adds reduced-damage cleave victims. Terrain checks reject blocked victims for both weapons. `GetMeleeProfile` accepts already-profiled stats and an optional weapon argument; Sword callers must pass `ERogueWeapon::Sword`.

Primary attack range is a separate additive multiplier: progression bonuses, Titan's Reach (+20% per rank × rarity), Farsight (+5% per rank × rarity), and applicable temporary bonuses enter once. The final multiplier has a 5× safety bound. Melee reach is `180 × primary range × sqrt(area)`, with a 1,200-unit safety ceiling replacing the former 300-unit limit. Sword angles cap at 178 degrees to prevent rear hits. Projectile flight is `900 × primary range` world units, independent of camera zoom. Its square root also broadens arrows and staff splash; chain search remains separate. Automatic and manual target capture require visible targets within the actual primary travel distance.

## Exiled Wolf

The fourth sword strike gains 40% damage from Exile's Fang. Its mutually exclusive keystone pairs are:

| Route | First option | Alternative |
| --- | --- | --- |
| Feral Sword | Colossus Fang: +60% primary range, up to +40° sword sweep (178° maximum), -25% attack speed; preserves the `StyxWolf.LonePredator` save ID | Blood Moon: every fifth sword strike adds 30% weapon power per second as a three-second bleed |
| River Pursuit | Moonlit Reprisal: the next sword strike within three seconds after dodge gains 60% damage | River Runner: charge recovery takes 30% less time, with a 10-Strength penalty; progression applies this once |
| Last Pack | Gravehide: taking health damage grants 25% reduction for two seconds, with a six-second recovery | Last of the Pack: 30% sword attack speed below 40% health |

Sword impacts, its intrinsic damage and weapon bleed use `Weapon.Sword` attribution. Rend keeps its separate weighted `Power.Rend` bleed attribution. Sword swipes use the shared visual system at the actual hit release.

## Healing and Rime Ward

Recurrent combat healing from kills, dodge talents and divine powers now uses `FRogueStats::CombatHealingFactor` (0.65). `Hero::Heal` applies it once, clamps to maximum health and cannot resurrect a dead character. Talent and power descriptions show the resulting amount; raw healing bonuses remain unscaled during stat aggregation. Heart pickups use their separately tuned 15%-of-maximum-health value and do not receive this additional reduction.

Rime Ward now absorbs the entire next eligible incoming hit after `max(6, 8 − 0.25 × rank × quality)` seconds without a hit. The absorbed hit consumes the shield and restarts its recovery immediately. It grants no extra invulnerability, so another hit in the same frame is not absorbed. Actual hits that other defenses mitigate also reset the safe timer. Pause freezes recovery. Readiness, total duration and remaining duration are exposed by `IsRimeWardReady`, `GetRimeWardRechargeDuration` and `GetRimeWardRechargeRemaining`.

## Authored checks

`ProjectRogue.Combat.ChargesCursorAimSwordCadenceAndWard` exercises real transient world actors for sequential charge spending/recovery, pause, stamina independence, movement scaling, manual aiming, sword collision and attribution, wolf signature and all six keystones, single-hit ward consumption, and reduced healing. It also checks camera-ray projection and the exact 2/N cadence mapping for both melee weapons.

The existing melee regression now checks independent release timing, cancellation and terrain blocking for both weapons. Existing combat assertions were adapted to charge-derived stamina and reduced healing. These fixtures use an uninitialized, nonpersistent progression subsystem and do not load or write a human save. Rendered validation should additionally verify B/menu cursor transitions, wolf animation and swipe orientation, charge readability, and ward consumption feedback.
