# Echo and Uncapped Armies Balance Pass

Date: September 25, 2026

## Goals

- Slow unconditional weapon and talent scaling so a strong build requires commitment.
- Keep allied armies spectacular without a global, per-source, wolf, or hidden pool cap.
- Turn every former positive summon-limit source into real passive bodies.
- Give basic attacks, Powers, and summon attacks one shared Echo rule.
- Make the final minute overwhelming without letting its extra bodies flood run XP.

## Echo contract

An eligible originating action can Echo once. The Echo starts at 50% of the
originating hit's damage. Echo-damage bonuses add percentage points and have no
maximum. Multiple enablers improve the same Echo and never create another one.
Echoes do not Echo and do not repeat critical rolls, procs, statuses, damage over
time, healing, resources, chains, splits, or other secondary effects.

Serialized talent, affix, Power, and evolution identifiers remain unchanged.
Legacy extra-attack and extra-projectile sources are interpreted as a shared
basic-attack and Power Echo enabler plus their authored Echo-damage bonus. A
Power Echo repeats each captured eligible root hit after 0.2s. Same-frame
multi-target hits share one bounded scheduling event; impacts that arrive later
from a traveling or persistent Power keep their own delay. No individual root
hit can repeat more than once, while chains, splits, return passes, damage over
time and hand-authored Echo evolutions cannot reserve another Echo.

## Army contract

The summon director admits every requested body and grows its reusable actor
pool as needed. Maintained formations and temporary bursts are source-owned,
large deployments are staged across frames, and a fallen maintained summon
reforms after about four seconds. Army size does not reduce per-summon damage.

`SummonCapacity` remains the stable saved stat identity but now means maintained
Bound Shades. The old base capacity grants nothing. Grave Pact grants one Bound
Shade per rank; Coven Circle grants one; Army Commander grants two; Hades'
Legion grants two while active; each positive equipment point grants one.
Army of the Forgotten and Procession of Styx already grant six bodies and no
longer add a redundant six. Packwarden's Bond maintains its own empowered pair,
and Pack Oath maintains another two Alpha wolves. Other wolves remain in play.

## First-pass tuning

- Shared summon damage base: `10 + 0.45 × run level`.
- Pack Bond: +8% summon damage and +4% summon attack speed per effective value.
- Grave Pact: +10% summon damage, +3% summon attack speed, and one Bound Shade per rank.
- Procession of Styx: +15% damage to all ghosts.
- Soul Harvest (historical rule): one soul per six kills and at its passive interval; four souls create rank-count ghosts for 10s; soul storage was uncapped. **Superseded October 1, 2026:** the reserve is now eight souls and a group can be recruited at most once every two seconds. Duration upgrades remain effective and there is still no shared army-size cap. See [the Evolution balance pass](EvolutionBalancePass.md).
- Funeral Rites: +1.5% damage per run level; its summon vulnerability is +10%.
- Final Surge ordinary enemies award 25% of their normal XP, with fractional XP preserved across kills.
- The Warden's already-reduced health and the existing Final Surge population schedule remain in place.

Permanent Strength and attack-speed talent gains were reduced broadly. Keiana's
range, finisher, dodge, and summon branches now require more focused investment;
Hecate's full permanent summon-damage tree reaches about +70% before run Powers.
Fresh playable characters deal 20% less basic-attack damage; their Power and
summon damage budgets are unchanged. Committing to Draw Strength, Tempered Point,
Runic Focus or Honed Edge now grants +30% basic attack damage per rank multiplied
by rarity. Quick Hands grants +10% attack speed per rank multiplied by rarity,
while weapon-specific speed upgrades retain their existing values. Titan's Reach
grants +20% basic attack range per rank multiplied by rarity.

Permanent attack speed retains full value through +20% and half value afterward,
but no longer has a positive gameplay cap. The old 0.25s, 0.12s and 0.10s attack
interval floors now share only a 0.001s technical safeguard.

| One-rank upgrade | Common | Magic | Rare | Unique | Legendary |
| --- | ---: | ---: | ---: | ---: | ---: |
| Weapon damage | +30% | +36% | +43.5% | +52.5% | +63% |
| Quick Hands | +10% | +12% | +14.5% | +17.5% | +21% |
| Titan's Reach | +20% | +24% | +29% | +35% | +42% |

## Validation scope

This pass intentionally uses a focused native validation set: editor compile,
stable save/catalog identities, one-Echo behavior, uncapped mixed armies,
passive summon sources, source removal/reformation, and affected combat math.
The exhaustive multi-seed balance and render matrices are deferred to the next
playtest cycle.

## Validation result

The Windows editor target compiled successfully on September 25, 2026. The
focused native run completed 9/9 tests with no warnings or failures, covering
one-Echo melee and ranged attacks, uncapped mixed armies, passive summon
sources, formation reformation, stable catalog identities, summon-only damage
scaling, Final Surge scheduling, and bleed/shield combat-text suppression.

The attack-speed, baseline-damage and universal-Power-Echo follow-up also
compiled successfully. Its reduced validation set passed 5/5 focused tests:
uncapped weapon cycles, exact rarity-scaled upgrade values, permanent stat and
Echo-grant aggregation, and delayed damage-only Power Echo delivery with
scaling, deduplication, recursion prevention, multi-target grouping, traveling
impacts, specialized-evolution compatibility, and suppression of Echo-driven
healing/resources/on-kill procs. The full multi-seed balance and render matrices
remain deferred to playtesting.
