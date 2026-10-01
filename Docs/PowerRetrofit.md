# Power delivery and ordinary upgrades — 0.22.0

Current 0.24.0 rules: [Unleashed cadence and scaling](UnleashedCadenceAndScaling.md),
[all 58 Evolution branches](EvolutionUnleashedLedger.md), and the
[upgrade compatibility matrix](PowerUpgradeCompatibility.md) supersede earlier
offensive timing and Evolution damage-budget expectations. Independent source
damage now includes a 1.5 multiplier, and the existing numerical tracks have
the revised coefficients recorded there. Historical measurements and research
values below remain labeled for their original version.

September 30 addition: major Evolutions now have a separate implementation
contract in `PowerEvolutions.md`. The delivery table below describes the base
forms; evolving one deliberately changes its delivery while preserving its
learned upgrades. Earlier deferrals in the retrofit research are historical.

This implementation follows `AbilityRetrofitPrompt.md` and
`PowerNumericalBaselines.md`. The numerical table in `RoguePowerUpgrades.cpp`
defines all 38 components, including explicit retained-baseline exceptions.
`PowerUpgradeCoverage.md` lists the new families. Validation results belong in
`Validation-PowerRetrofit.md`; source implementation alone is not test evidence.

## Delivery

| Power | Implemented delivery and budget |
| --- | --- |
| Tidal Wave | A 500-unit/second crest travels from the player to a captured nearby target position. One hit per enemy across travel and impact. Straight terrain clipping; Ebb repeats captured hits from the impact location. Crest retains its source vulnerability and protected-enemy displacement rules. |
| Riptide | Every fifth basic attack releases a 700-unit/second, 600-reach lance with 32 base radius. Targets can be pierced once each at full damage; the source's contradictory attenuation values were not imported. Existing Twin Wake side pulses and Receding Water remain. |
| Static Field | A core travels at 160 units/second for three seconds. Pulses occur at 0.35, 1.35 and 2.35 seconds at the real captured core positions. Its radius, Electrified status, perimeter control and every-third-pulse Echo remain. No extra contact damage. |
| Olympian Tempest | Up to eight distinct targets receive strikes spaced 0.12 seconds apart, starting after 0.08 seconds. Dead targets are skipped. Storm Brand and captured Storm Focus remain. |
| Eternal Winter | Three animated ice masses gather around the player. Release follows a movement stop after 0.6 seconds, stationary readiness at 1.1 seconds, or a 2.4-second timeout. A 0.42-second flight ends in one 260-radius impact; visual mass count does not multiply damage. Whiteout and Winter Shelter occur once. Charge controls release timing, not an undocumented damage multiplier. |
| Blood Nova | Six animated outward components illustrate one expanding 0.45-second footprint. Every enemy is hit once; Blood Price receives the combined bleeding-target count once. |
| Deluge | Three captured rain landings at 0.30, 0.55 and 0.80 seconds, each with 125 base radius. Each enemy receives at most one landing per salvo. Healing occurs once per cast with its existing separate cooldown; Aftertide and Sanctuary occur once. |
| Stolen Time | A forward rift arms after 0.45 seconds. Player contact within 55 units then deals the 200 anchor; otherwise expiry at three seconds deals 100. A rift never produces both results. Existing cooldown benefit, slow, Time Echo and Borrowed Moment remain. |
| Sacred Ground | A planted sanctuary displays for 1.6 seconds and pulses after 0.15 seconds. Its 3,000 anchor is divided among eligible, unobstructed targets. Consecration repeats captured per-target amounts, rather than dividing again or selecting new enemies. Healing stays separately limited. |
| Retaliation | The existing damage-taken trigger releases a 0.10-second spectral counterstrike centered on the player. This preserves dead-source and status-damage triggers because the current callback has no attacker argument. Counterblast and Resolve remain. |
| Divine Reprisal | Two forward sacred bolts on every fourth basic attack. Each may damage one enemy, then visibly linger for 0.45 seconds. A missed bolt can hit its first enemy while lingering at maximum range. Crossfire alone grants distinct targeting. |
| Wild Hunt | Five individually aimed arrows on every third basic attack. Existing two jumps, 75% retention, Barbed Flight and Scattering Hunt remain. |
| Ion Sparks | The critical-hit spark visibly travels at 900 units/second to a captured destination. Grounding and Fork require a successful first arrival. The extra Fork leg is half damage and cannot generate another Echo. Lost targets do not transfer the strike. |

Mastery effects, including Bloom, Brand, Ember and Frozen Spikes, are described
in `Validation-MasteryMotion.md`. Their names and stable identities remain.
Moon Scythe uses its existing flat animation, Twin Moons and moving-player
return. Stone Ward remains clockwise, two/four/six stones plus Wild Concord's
one extra stone, with uncapped repeat contact opportunities. Summon populations
and distinct formations remain uncapped.

## Numerical pipeline and compatibility

Mapped raw components use `source anchor × normalized Common rank curve ×
parent rarity`. Signed flat upgrade additions follow that component, then the
power's percentage/specialization modifiers and existing hero/source scaling
apply once. Independent upgrade rarity never multiplies parent rarity again.
Only display values round to whole numbers. Healing keeps decimal precision.

Ordinary numerical tracks are appended as `PowerUpgrade.<parent>.<family>`.
The existing catalog order, `PowerEvolution.*` behavioral IDs, specializations,
mastery receipts and saves remain stable. New numerical tracks normally have
three ranks. Tidal Wave and Ember Fan's Relentless Wave is limited to two ranks:
each Common rank adds 20% cast rate and subtracts 20 flat direct damage, scaled
by that upgrade's rarity. Even rank-two Legendary leaves 16 direct damage on a
Common rank-one parent before other modifiers. Rate bonuses divide intervals
by `1 + bonus`; they do not subtract the percentage from the interval.

Owned-parent validation applies to ordinary offers, rerolls, locks, banishes,
fallbacks and final selection. Existing category/parent draft weights remain.
No ordinary choice, including an exhausted-pool fallback, grants a new power.
The weapon remains separate, dash modifiers remain passives, and only the two
exploration Scrolls plus four designated timed-elite Scrolls acquire powers.

World-space cast positions rebase together; targets use weak references.
Gameplay collision does not depend on availability in the visual-effect pool.
Menus pause clocks and a new run clears casts, heat, contacts and queued Echoes.
Captured Echoes use the original source-side amount without new target searches,
status application or proc generations.

## Deferred roles

Clay Guardian overlaps the existing Captain/warrior frontline and Alpha pursuit
roles; its committed roll would need a separate encounter-space budget. Chained
Star overlaps Stone Ward's contact defense and Moon Scythe's passing blade role.
Both remain candidates rather than adding another similar acquisition now.
No placeholder power, quest or unlock was added. Major transformations are
listed separately in `EvolutionBacklog.md`.
