# Lunar Volley and meaningful upgrade previews — 0.24.0

This pass makes the existing Moon Scythe multishot repeatable and audits the
relationship between upgrade previews and real attack timing. It does not add
a new independent power or a new Evolution.

## Lunar Volley

The stable ID `PowerEvolution.MoonScythe.TwinMoons` and catalog index 239 are
preserved. Its new display name is Lunar Volley. A repeatable catalog flag
allows another rank each time it is selected, rather than promoting its fixed
Common rarity. Nominal historical `MaxRank` metadata does not limit this track.

The volley contains one plus the learned rank in simultaneous crescents.
Rank zero retains the original full-damage single scythe. Rank one produces
two 70%-damage scythes, preserving existing behavior; all later scythes retain
that same per-blade multiplier. The total fan stays 16 degrees and every blade
inherits applicable damage, travel, size, Return Flight and Echo behavior.
No progressive damage split or gameplay count cap is introduced.

Lunar projectiles allocate separately from the existing ordinary projectile
budget. They neither fail because that budget is full nor prevent enemy or
other power shots from using it. A genuine allocation failure cancels a whole
unreleased volley and retries, preserving simultaneous release and preventing
partial free casts. The existing lifetime, return, collision and cleanup rules
still apply. Integer representability is guarded independently of gameplay.

Ownership, the six Scroll acquisition boundary and separate weapon progression
remain unchanged. Repeatability never overrides a banish or creates duplicate
cards in one draft. Parent-first offer weighting is retained.

## Timing audit

The 0.24.0 cadence overhaul supersedes the earlier 0.22.1 damage-only exception.
Every committed improvement belonging to an owned power adds uncapped,
rarity-aware offensive cadence investment. This includes parent ranks, all
attached upgrades, repeated Lunar Volley ranks, and meaningful rarity gains,
both before and after Evolution. Initial acquisition is excluded. Its total
purchase count and accumulated weight are separate from the three-step
Evolution eligibility counter. See `UnleashedCadenceAndScaling.md`.

Offensive cadence, travel speed, summon replenishment, damaging pulses and
protected healing intervals remain separate concepts. All 38 independent
powers report their actual cast, pulse, summon-attack, trigger or orbit clock.
Weapon-triggered powers spend their own accumulated release credit without
changing the basic weapon's rate. War Cry and attached weapon upgrades have
their own cadence source; shared passives stay outside acquired-power and
Evolution ownership.

All owned-power upgrades require previews evaluated at the proposed rank and
rarity, with the same cooldown factors, specialization modifiers and minimum
intervals used by combat. Offers that cannot improve the effective result must
be excluded consistently, including restored locks and authoritative selection.
An upgrade with a separate meaningful effect or an explicit damage tradeoff
must be evaluated using all of its effects.

The old `Validation-LunarVolley-0.22.1.md` records the earlier release only.
The 0.24.0 source changes and new tests are documented in
`UnleashedCadenceAndScaling.md`; do not treat authored tests as executed proof.
