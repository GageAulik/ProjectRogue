# Damage types and statuses

The September 15 mastery revision separates six exclusive damage types from
delivery properties. Each health-loss event is Physical, Magic, Fire, Lightning,
Ice, or Earth. The same event may also be melee, projectile, area, summon,
weapon-power, and/or damage over time. Delivery breakdowns overlap; damage-type
breakdowns partition the total. Neither is added to the overall damage twice.

`RogueDamage.h` defines the common packet and additive type-bonus values.
`ARogueEnemy::TakeTypedHit` is the single intake path for outgoing player damage.
The calculation applies the relevant attacker type bonus, the defender's
matching resistance, any matching electrical exposure, existing hex, and the
existing execute modifier where applicable. Resistances are bounded to -100%
through 95%; negative resistance means vulnerability. Legacy physical armor is
combined with Physical resistance only. Existing unrelated nonphysical damage
remains Magic unless its named source has an explicit mapping.

The existing Shield Skeleton pool remains separate. The hit that breaks its
shield never spills into health and cannot apply a new status to the protected
body. The directional shield of the Bronze Revenant still reduces frontal
Physical hits; flanking and nonphysical attacks bypass that directional defense.
Shield damage and overkill do not count toward mastery or health damage numbers.

## Status rules

Direct elemental damage does not automatically inflict a status. A power must
explicitly supply an application chance, duration, and strength. Chances are
rolled with the run's random stream; duration is limited to 12 seconds per
application. Four fixed status records bound memory and prevent unbounded stacks.

- **Burning:** Fire damage over time. Strongest active burn wins; it does not
  stack. Reapplication refreshes duration. A weaker unrelated source cannot
  prolong or take ownership of a stronger burn.
- **Decay:** Magic damage over time, with the same independent strongest-effect
  rule. Burning and Decay can coexist.
- **Electrified:** Increases Lightning damage received by the specified fraction,
  up to 30%. Does not increase Physical, Magic, Fire, Ice, or Earth damage.
- **Frost:** Slows movement by the specified fraction, up to 65% for ordinary
  enemies and 25% for the Warden/Asterion. The strongest of Frost and the existing
  slow applies; their reductions never multiply. Committed attacks retain their
  readable timing.

Burning/Decay snapshot their attacker's matching type bonus on application;
each tick applies the target's current matching defense and hex. Ticks cannot
crit, execute, apply further statuses, or dispatch weapon on-hit effects. A
long frame deals damage only for the effect's remaining lifetime. Ordinary death
callbacks still execute once if a status kills an enemy.

Existing bleed, slow, and hex keep their established rules. Bleed remains a
strongest refreshed three-second effect and retains its existing armor bypass.
It now receives the Physical bonus once when applied. The existing split
attribution between a weapon and Rend is preserved. Hex remains a general
vulnerability and stacks multiplicatively with matching electrical exposure.

## Attribution and compatibility

Stable telemetry source IDs remain `Weapon.Bow`, `Weapon.Spear`, `Weapon.Staff`,
and `Weapon.Sword`; display names are Shoot Arrow, Spear Thrust, Staff Bolt, and
Sword Slash. A power's source is `Power.<stable ID>`; a summon's source is
`Summon.<owning power ID>`. Status ticks retain their originating source, and a
stronger replacement takes ownership only of future ticks. General stat bonuses
remain attributed to the attack they modified.

Projectile chains preserve type and source while scaling damage and status DPS
by their retention. Split children preserve type/source but cannot recursively
split, dispatch on-hit attacks, or reapply status payloads. Summon requests support
an explicit type/status override independently of their melee/projectile delivery.

Run reports retain exact actual health damage per source and additionally show
damage by type. Warden/Asterion actual-health-hit counters persist throughout a
run, independently of the bounded recent-hit history used for death summaries.
These counters exclude fully avoided or absorbed hits.

Focused native validation: `ProjectRogue.Combat.TypedDamageStatusesAndAttribution`.
