# 0.19.1 refinement

September 18, 2026. This update implements the player's specific shrine, fruit,
Hoplite Ricochet and enemy spellcaster-art requests. It does not implement the
separate proposed sword-range, attack-speed or XP rebalance.

## Life offerings

`RogueHealingBalance::ShrineLife` is 20. Demeter's Mercy uses the normal
actual-restoration path, with the existing shrine-menu exception. It cannot
overheal, restore a dead hero or be accepted at full Life. The source continues
to appear separately in playtest healing reports.

`RogueHealingBalance::WorldSacrificeLife` is 10. Charon's Tithe, Cursed Altar,
Burial Trial and Fruit Tree use this same flat amount in availability checks,
signed descriptions and payment. The shrine catalog stores `LifeCost`, not a
Maximum Life fraction. This is a non-saved definition field; shrine and item
identities remain unchanged. Sacrifices require current Life strictly above
10, and still bypass hostile-hit wards and dodge immunity. Their sites are
consumed once before rewards. Fruit gives one ordinary run-level choice, with
no healing or independent power acquisition. All other rewards are unchanged.

## Hoplite Ricochet

Spear Ricochet adds one jump per rank to `ChainCount` and 1.5 percentage points
of retained damage per rank × rarity value, with the existing 75% ceiling.
The third attack already releases a real weapon projectile; it now receives
these jumps instead of the sword's speed/damage conversion. The first two
attacks remain melee. Farsight, weapon-family affix conversions and the Sword,
Bow and Staff Ricochet behaviors are preserved.

At maximum spear Ricochet rank, rarity-only promotions are excluded through the
shared eligibility check: the native 75% retention already meets the cap, so
these offers would have no effect. Ranks one through three remain available.
The same rule handles stale callbacks, locks, rerolls and small choice pools.

The original projectile implementation handles target selection, damage falloff,
no-repeat hits and a shared finite jump budget across the primary and reduced
extra spears. Echoes still cannot trigger on-hit powers. This update does not
alter projectile collision or terrain rules.

## Original enemy spellcaster artwork

The built-in image-generation tool produced `ArtSource/CasterProjectile/EmberBolt.png`.
Its complete prompt is preserved in the same directory as `GenerationPrompt.txt`.
The four warm ember poses distinguish hostile spellcaster attacks from the
existing purple player staff bolt. Original source pixels are preserved;
measured crops, coarse sampling and a core-centered pivot are applied when
rendering. Damage, radius, speed and lifetime remain gameplay properties.

## Verification

The full native run completed 211 tests: 210 passed initially. The new caster
test alone failed because its default tolerance rejected a one-step float
difference between `12.f * 1.2f` and `14.4f`. An explicit 0.00001 damage tolerance
and a separate exact hit-radius assertion fixed the test; its focused rerun
passed without changing production combat values. Five copied save profiles
also passed exact retention, reload and input-unchanged checks.

Packaged Shipping render checks passed 61 assertions each at 1600×900 and
1920×1080. All six screenshots were visually inspected at gameplay size,
covering eight headings, four frames beside the existing purple staff bolt,
and actual ordinary/elder caster firing. No rectangular background, crop
clipping, core drift or excessive detail was observed. A representative capture
is saved as `Docs/Images/CasterProjectile-0.19.1.png`.

After the final eligibility correction, all 18 Divinity tests and nine Power
Scroll tests passed, including the new no-op-offer regression. Across the full
run and focused reruns, all 212 unique tests have a passing result with no
unresolved failures. `Saved/Validation/Refinement191/VerificationSummary.json`
records which run last checked each test. Editor and final Shipping build/cook
both succeeded; the final cook reported zero errors and warnings.

All runtime checks use disposable profiles and exit automatically. The user's
0.19.0 session was left untouched; the new release is not opened for normal play
after delivery. Packaging details are recorded in
`Saved/Validation/Refinement191/Package.json`.

The verified Windows x64 Shipping release is
`Releases/ChroniclesOfStyx-0.19.1-refinement-Windows-x64.zip` (466,253,467 bytes).
It contains 34 runtime files, with four development metadata files excluded.
ZIP CRC and required-runtime checks passed; no saves, logs or source files are
included. SHA-256:
`218d02b66cdb42cbc049d583e9f0a6b4d1830188fb6547c131e8419258652a39`.
