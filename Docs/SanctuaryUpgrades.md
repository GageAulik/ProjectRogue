# Sanctuary upgrades and readable ground warnings

The Golden Light stands in the sanctuary's center. Interact with it to open
Difficulty. The Blessing Altar stands between the Memorial of Heroes and
Hephaestus' Forge. Interact with it to buy charges for the character shown in its
menu. These stations use the normal nearby interaction prompt.

## Difficulty

Difficulty ranks are refundable account purchases paid with obols. Plus buys
and activates the next rank. Minus removes the highest rank and refunds its
original purchase price. Each modifier has one rank count; a refunded rank must
be purchased again to restore it. Changes save immediately in the sanctuary.
Each descent copies its starting difficulty, which cannot change during that run.

| Rank type | Effect per active rank | Equipment rarity bonus | Rank costs in obols |
| --- | --- | --- | --- |
| Unyielding Foes | Enemy health +20% | +12% | 100, 250, 500, 900, 1400 |
| Cruel Blows | Enemy damage +12% | +12% | 100, 250, 500, 900, 1400 |
| Relentless Pursuit | Enemy movement speed +4% | +12% | 150, 350, 650, 1050, 1600 |
| Elite Legions | Elite spawn frequency +20% | +15% | 150, 350, 650, 1050, 1600 |
| Restless Host | Ordinary enemy spawn rate +10% | +12% | 100, 250, 500, 900, 1400 |
| Deadly Salvos | Each enemy ranged projectile gains one additional bolt | +20% | 250, 600, 1200 |

Bonuses add across ranks. The health, damage and speed factors multiply existing
enemy and encounter scaling. Elite frequency shortens the director's normal and
post-miniboss intervals, while existing boss/trial and recovery gates remain.
Additional bolts form a centered fan with 6 degrees between bolts.

Restless Host has five ranks and defaults to zero for existing profiles. Its
spawn-rate bonus and larger ordinary crowd ceiling use the same captured run
snapshot and original-price refunds as other difficulty ranks. The opening
minute stays unchanged; the bonus ramps in from 60 to 120 seconds. It does not
increase the number of Power Scrolls or change champion/boss schedules, trial
limits, enemy damage, or enemy movement speed.

Equipment rarity increases the relative weights of Magic, Rare, Unique and
Legendary equipment by the combined bonus. Common's weight is unchanged. This
does not add drops or represent percentage-point gains in any rarity's final
probability. Enemy equipment drops, chests, cursed altars and encounter rewards
use the captured bonus. Existing guaranteed minimum rarities are preserved. At
zero bonus, item generation retains the previous random-number behavior.

## Permanent blessing capacities

Each character starts with zero purchased charges. Each rank adds one charge to
that character's starting capacity, up to five charges of each type. Buying for
a character displayed in the altar does not change the currently played hero.
Purchased capacities survive runs and restarts. Remaining charges, banishes and
held offers belong only to the current run.

| Action | Rank costs in obols | Run behavior |
| --- | --- | --- |
| Reroll | 100, 250, 500, 900, 1400 | Replace unlocked choices; held offers remain exact. |
| Banish | 150, 350, 650, 1050, 1600 | Exclude one power from future offers this run without removing acquired effects. |
| Lock | 200, 450, 800, 1250, 1800 | Hold a specific power, offered rank and rarity through rerolls and the next level-up. |

The blessing screen puts Reroll, Banish and Lock beside the cards, with gold, red
and green icons and remaining counts. Reroll acts immediately. Banish and Lock
arm a mode; click the desired card to use it, or press Escape to cancel. The
keyboard shortcuts are R, X and L. Ordinary card selection still accepts a
blessing.

A lock is a reservation, not a free blessing. Taking another card carries the
held offer to the next level-up. Taking the held card clears its reservation.
The promised next-level offer can be renewed with another charge; repeated
clicks on the same screen cannot renew it repeatedly. Banish removes a held
offer if that power is selected. Invalid, canceled or exhausted actions spend
nothing. A reroll spends only when it changes an unlocked choice. If no legal
replacement exists, the action is unavailable; ordinary progression remains
possible.

## Art and placement

The Golden Light uses an eight-second looping material with descending rays and
motes over a bronze ground seal. It sits behind the player and preserves combat
readability. The Blessing Altar uses original generated stone-and-bronze art,
cleaned transparency and an animated amber bowl. Its source, prompt, preparation
and import workflow are recorded in `ArtSource/SanctuaryUpgrades/README.md`.

Interaction halos use asset-specific visual offsets to center beneath each
platform. Their logical locations and activation ranges are unchanged.

Hostile ground warnings combine a fixed faint footprint and narrow pixel-stepped
border with a second, brighter cast-progress fill. Circles expand outward from
their center; cones advance toward their outer arc; lanes and capsules fill from
their start toward their end; annuli fill from inner to outer radius while keeping
the safe center empty. The full affected area remains visible from cast start.
Progress follows the actual ability windup and reaches the boundary at release.
Active persistent and traveling hazards have their own filled phase.

Normal enemies, elites, minibosses and the end boss share this rendering path.
The legacy HUD outlines and Asterion's copper/cyan foot/recovery rings are removed;
boss names, health bars and attack text remain. Warning cancellation and lifetime
must follow the underlying ability. Shape captures alone cannot prove this:
validation also exercises actual enemy casts and the active Asterion stomp wave.

## Persistence and validation

Save schema 8 retains the stable account difficulty IDs and adds recorded paid
prices. Migration from schema 7 preserves selected ranks, refunds purchased but
inactive ranks once using the historical schema-7 prices, and records the paid
prices of retained ranks. An exact original-file backup precedes migration.
Previously introduced per-character blessing capacities and all stable character,
item, talent and power IDs remain intact. A failed purchase, refund or migration
must preserve the prior balance and profile.

Native tests under `ProjectRogue.Sanctuary` cover purchases, reload, rollback,
version-six/seven migration, exact-price refunds, rarity weights, charge use, banishes and exact lock
lifetime. Ground-warning tests compare visual shape containment to combat
geometry. The opt-in `-RogueSanctuaryAudit` uses a transient profile and public HUD
actions to exercise both stations, normal/enlarged text, actual enemy stat
scaling, blessing controls and two run starts. It also verifies that real player
save/settings files remain unchanged. Rendered output goes to
`Saved/Validation/Sanctuary/<RogueSanctuaryLabel>/`.

### Initial sanctuary feature validation — September 12, 2026

- Editor build succeeded. Final incremental build includes the singular
  "1 charge each run" wording correction.
- Full native suite: 90 passed, zero warnings or failures. Report:
  `Saved/Validation/SanctuaryUpgrades-Native-01/index.json`.
- Rendered integration audit at 1600 × 900: 88 passed, zero failures, 13 images.
  Report: `Saved/Validation/Sanctuary/Standard-01/Report.json`.
- Rendered integration audit at 1920 × 1080: 88 passed, zero failures, 13 images.
  Report: `Saved/Validation/Sanctuary/Large-01/Report.json`.
- Both audits exercised normal and 1.35 interface text. Menu and blessing-card
  captures were visually reviewed for containment, controls and lock identity.
  The larger launch confirms the golden beam and ground seal after initial
  shader preparation. All four warning silhouettes were visually reviewed over
  the production terrain.
- The audits verified byte-for-byte preservation of existing editor/packaged
  profiles and settings. No packaged release was created by this change.

### Refundable difficulty and cast-fill revision — September 12, 2026

- Editor build succeeded: `Saved/Logs/Build-CastWarnings-01.log`.
- Full native suite: 93 passed, zero warnings or failures. Report:
  `Saved/Validation/CastWarnings-Native-01/index.json`.
- Native coverage includes thirteen actual enemy attack variants, authoritative
  windup/release timing, pause, cancellation, death, pursuit relocation, world
  rebasing, active stomp bands and charge heads. Difficulty coverage includes
  original-price refunds, failed-save rollback and one-time version-seven
  migration with an exact backup.
- Rendered integration audits at 1600 × 900 and 1920 × 1080 each passed all
  198 checks and produced 43 images. Reports:
  `Saved/Validation/Sanctuary/Cast-Standard-01/Report.json` and
  `Saved/Validation/Sanctuary/Cast-Large-01/Report.json`.
- Normal and 1.35 text layouts cover zero ranks, refunds, insufficient obols and
  maximum rank. Real circle, cone, lane, capsule and annulus casts were captured
  at 0/25/50/75/100 percent, followed by the active stomp wave. Visual review
  confirmed distinct footprint/progress layers, an empty annulus center and
  removal of the legacy HUD rings.
- Both rendered audits confirmed byte-for-byte preservation of player profiles
  and settings. The full pixel-art overhaul remains the next art phase; this
  revision changes warning rendering and records that direction in ArtDirection.
