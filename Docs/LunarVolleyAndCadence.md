# Lunar Volley and meaningful upgrade previews — 0.22.1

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

Parent rank does not generally control cast frequency in the current game.
Many parent upgrades increase damage while their attacks retain the same
interval. Those are valid improvements and do not receive an automatic speed
buff. Offensive cadence, travel speed, summon replenishment, damaging pulses
and protected healing intervals remain separate concepts.

Actual cadence upgrades require previews evaluated at the proposed rank and
rarity, with the same cooldown factors, specialization modifiers and minimum
intervals used by combat. Offers that cannot improve the effective result must
be excluded consistently, including restored locks and authoritative selection.
An upgrade with a separate meaningful effect or an explicit damage tradeoff
must be evaluated using all of its effects.

Focused implementation results, timing measurements, screenshots and release
checks are recorded in `Validation-LunarVolley-0.22.1.md` after verification.
