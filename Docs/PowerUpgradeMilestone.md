# Power upgrades and run inspection — 0.17.0-powers

September 30 addition: the current three-improvement Evolution counter, Divine
Spark collectible and small Powers-overview additions are documented in
`PowerEvolutions.md`. The historical validation record below covers 0.17.0 only.

September 16, 2026. This pass implements the approved navigation, dodge collision,
Fruit Tree, dash-passive and power-upgrade prompt. The six-scroll schedule and
weapon/passive separation remain in `PowerMasterySystem.md`.

## Behavior

- A fresh Tab opening starts on Powers. Permanent Talents has Back to its actual
  parent and a separate Return to Run control. Escape dismisses inspection first,
  returns nested talents to its parent, and closes the root overview. Tab closes
  any overview page. Closing/changing pages clears stale focus and talent dragging.
- Hostile swept collision excludes the hero during the separately tracked dodge
  immunity interval, including its grace period. The same sweep still reaches
  allies beyond the hero. Normal hit immunity and shields retain their previous
  collision behavior. A missed crossing cannot apply damage retroactively.
- Fruit Tree grants one run level. The actual Life cost is unchanged and its
  signed numbers retain red costs and green gains. Its other choice is unchanged.
- Glacial Trail now belongs with dodge passives. All prior catalog indices and
  mastery quest IDs remain. No quest receipt, permanent XP bonus or weapon identity
  is reset by the category change.
- All 38 independent powers receive two new attached choices. The complete
  roster, descriptions, prerequisites and limits are in `PowerUpgradeCoverage.md`.
- Level-up categories and owned parents are weighted separately so catalog growth
  cannot automatically swamp the pool. Six-slot acquisition, scroll persistence,
  edge markers, forge salvage and saved loadouts keep their existing rules.

## Verification record

- Editor Development build succeeded. `Saved/Validation/Mastery/PowersNative02`
  records **180 passed, 0 failed, 0 skipped** native tests. Coverage includes the
  six-scroll acquisition sequence, streaming/rebasing, ordinary level-up isolation,
  save identities, category weighting, conditional eligibility, dodge sweep/grace,
  navigation/read-only talents, one-level Fruit Tree, delayed effects, summon pool
  reuse, projectile targeting and actual damage attribution.
- The copied-profile check passed for five existing profile versions (6, 8, 9,
  10 and 11), retaining inventory, ranks, reward receipts, obols and reload data.
  Input copies were unchanged. Glacial Trail's original three mastery definitions
  and earned XP remain covered separately by the native suite.
- Normal and enlarged-text rendered audits each passed **59 checks** at 1920×1080
  (`PowersRender02`, scale 1.0; `PowersLarge02`, scale 1.35). Actual controller
  inputs and rendered hitboxes exercised Powers → Talents → Back, Equipment →
  Talents → Escape, Tab close/reopen, real upgrade selection and its owned tooltip.
  Nine screenshots per scale were saved; the Back controls and upgrade cards/
  tooltip were visually reviewed with no clipping. The earlier render audit's
  duplicate input-stack processing was corrected before these successful runs.
- Windows Shipping build/cook/stage/archive succeeded as
  `Saved/FriendBuild/Archive-Powers-20260916-01/Windows`.
  The standalone executable passed **59 menu/tooltip checks** at scale 1.35
  (`PowersShipping01`) and **68 scroll-flow checks** (`PowersShippingScroll01`).
  The latter collected both initial exploration scrolls and four scheduled
  rewards, acquired six distinct powers, removed consumed markers, and verified
  that an ordinary level-up still improves the separate weapon/owned build.
  These checks use isolated profiles, accelerated encounter times and frozen
  combat for presentation; they are not normal-rule difficulty playthroughs.
- Release: `Releases/ChroniclesOfStyx-0.17.0-powers-Windows-x64.zip`
  (462,134,630 bytes). The ZIP passed CRC checks, contains 34 runtime files,
  includes the Windows runtime and notices, and excludes saves and development
  files. Its manifest and SHA-256 are recorded in
  `Saved/Validation/RunUpgrade/Powers-Package.json`; a checksum file sits beside
  the ZIP. The extracted release includes `Play.bat` and `Play-DX11.bat`.

## Controlled damage comparison

`ProjectRogue.Evolution.ActualDamagePairedBalanceProbe` runs twelve 10-second
fixtures: four weapon controls, four six-power builds, and those same four builds
with both new upgrades for each power. All use level 20, rank-3 powers, rank-2
weapon upgrades, the same seed and sixteen stationary, harmless targets. These
are diagnostic grants, not equally expensive builds or simulated normal runs.
The test advances real attacks, projectiles, status effects and summon attacks;
reported damage reconciles to enemy Life lost. Persistent profiles are disabled.

| Fixture | Baseline total DPS | Upgraded total DPS | Weapon share, before → after |
| --- | ---: | ---: | ---: |
| Spear, ground powers | 1,236.20 | 1,650.89 | 8.0% → 6.8% |
| Bow, projectile powers | 964.45 | 1,468.25 | 5.5% → 3.6% |
| Sword, powers and summons | 1,827.96 | 2,368.68 | 15.7% → 12.1% |
| Staff, summon powers | 2,829.34 | 3,220.69 | 5.7% → 5.2% |

Weapon attack counts, intervals and dedicated weapon multipliers remain equal
within each pair. Vulnerability effects can still increase damage taken from a
weapon. Source-by-source values are in `Saved/Logs/Mastery-PowersNative02.log`
under `BALANCE SOURCES`. The dense target field favors area damage and summons;
these numbers are **not** a weapon ranking, normal-run DPS estimate, or evidence
of human-tested difficulty. Full-run balance remains a playtest question.
