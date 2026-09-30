# Mastery progression — 0.16.0-mastery

This revision adds a longer account progression path, a bounded power loadout,
weapon mastery, typed damage, head equipment, and a rebuilt quest board. The
production camera and existing movement/terrain rules remain unchanged.

## Player-visible changes

- A run can acquire six independent **Powers**. Ranks, rarity improvements and
  attached specializations retain their parent's slot. Conditional independent
  attacks and summon-producing powers count toward the six.
- **Passives** have no shared slot limit. Their individual rank limits remain.
- Every weapon supplies one free **Weapon Power**: Shoot Arrow, Spear Thrust,
  Staff Bolt or Sword Slash. Sixteen weapon upgrades provide ordinary progression
  and mastery-gated options without taking acquired-power slots.
- Eight new powers add short cones, close sweeps, fixed ground effects, an
  advancing fissure, an expanding ring, delayed ice spikes and a critical-hit
  brand. They broaden builds beyond distant projectile attacks.
- Physical, Magic, Fire, Lightning, Ice and Earth are actual damage types.
  Equipment bonuses, enemy resistances and attributed statuses use that type;
  projectile, melee, area, summon and damage-over-time delivery remain separate.
- The new **Head** slot supports four helm/hood/circlet bases. Drops, shared
  collection, filters, comparisons, forge transactions, dealer stock and saved
  character loadouts use the same normal equipment paths.
- The quest catalog contains **222 objectives**: 45 chapter quests, 48 character
  story quests and 129 mastery quests. Higher mastery tiers require focused
  damage contribution, difficulty ranks and successful runs. Reactive powers
  have lower, source-appropriate damage targets.
- Each unique completed quest adds **+0.25% run XP** for all characters. The
  current complete catalog yields +55.5%. This bonus applies once to collected
  run XP, with fractional carry. It does not increase permanent character XP or
  the fixed number of levels granted by an event.
- The quest board uses a dense seven-by-seven icon grid, a broad detail panel,
  chapter/story/mastery navigation, hidden disconnected objectives, page controls
  and a completion/XP footer. Original stone/bronze artwork and new icons are
  preserved in `ArtSource/Mastery`.

## Combat pacing

Later ordinary waves emphasize melee, shields and hounds instead of adding
projectile spam. Archers still wait until 90 seconds. Recovery beats and escape
lanes remain. Bullet-hell patterns belong to the Warden.

The balance passes exposed a developed Hecate army defeating the earlier Warden
in roughly nine seconds. Subsequent simulations and final tuning are recorded in
the balance results documents. These are automated normal-rule runs, not human
playtests; configured veteran accounts are labeled separately from earned
progression retries.

Strength and War Cry now affect basic attacks as their descriptions promise,
without also increasing independently scaled power damage. The shared bonus
formatter and established saved identifiers are retained.

## Saves and achievement integration

Save schema 12 appends Head after both existing ring positions. It preserves
the eight old equipped GUID positions, inventory, currency, pending forge data,
character progression and rewards. Quest catalog migration preserves already
earned completion/reward records without granting them twice. Older active
progress is migrated against the frozen original requirements.

`Config/QuestAchievementMapping.json` maps all 222 stable quest IDs to unique
platform achievement IDs. The existing idempotent delivery interface remains
ready for a future Steam adapter. This release does not include a Steam App ID
or claim live Steam achievement delivery.

## Validation record

`MasteryBuild10.log` records the successful final editor compilation.
`Saved/Validation/Mastery/Native04/index.json` records **151 successful tests,
zero failures, zero warnings and zero tests not run**. This includes real weapon
upgrade damage isolation, typed damage/status attribution, power acquisition,
helm transactions, quest rewards/XP, boss projectile piercing and existing game
regressions.

The final copied-profile audit passed for all five supplied save versions
(6, 8, 9, 10 and 11). Original inputs and migration backups were byte-exact;
retained data and reloads matched. The live player profile was not used as a
test fixture.

`Render04User/Saved/Validation/QuestMastery/Render04/Report.json` under the same
validation directory records **1,165 passing checks, zero failures and 44
screenshots**. Actual viewport and PNG dimensions were verified at 2560×1440,
1920×1080 and 1280×720, including 135% text at 720p. The board, hidden/revealed/
completed states, long mastery text, pages, rewards, powers, passives, weapon
upgrades and Head equipment were visually reviewed. These are explicit isolated
display fixtures, not screenshots of the player's earned progress.

Representative captures are preserved in `Images/Mastery/QuestBoard.png`,
`Powers.png` and `HeadEquipment.png`. The later final weapon calculation fixes
were covered by Native04; they do not change the reviewed menu geometry.

The final Shipping compile and cook/package both succeeded. The packaged game
passed **1,146 checks with zero failures across 44 screenshots**, recorded in
`ShippingRender01User/Saved/Validation/QuestMastery/ShippingRender01/Report.json`.
The packaged powers screen was also visually reviewed with its cooked artwork.
Intermediate failures remain in `Saved/Validation/Mastery` and their build logs.

Final configured veteran simulations produced three victories, with boss fights
lasting 49–83 seconds. The hoplite lost after 98 seconds with 0.63% boss health
remaining. All four reached phase three and all five boss patterns. These are
one-seed automated results, not an estimate of human win rates. Final results,
earlier earned-progression attempts and remaining mastery-balance limits are
recorded in `MasteryBalanceResults.md`.

## Windows build

`Releases/ChroniclesOfStyx-0.16.0-mastery-Windows-x64.zip` is the final Shipping
package (454,018,632 bytes). Its CRC and required runtime files were verified;
saved games and development files are excluded. Extract it and run `Play.bat`.

SHA-256:
`40ef9a7e633e65cdb074266f2684e30d43e77e77fe3a6ef6783d797b1a319a66`

The package manifest is `Saved/Validation/Mastery/ShippingPackage.json`.

Further implementation details:

- `PowerMasterySystem.md`: classifications, weapon tracks and specializations.
- `DamageTypesAndStatuses.md`: damage intake, status stacking and attribution.
- `QuestJournal.md`: discovery, persistence and reward rules.
- `MasteryBalanceMethod.md`: simulation fixtures and their limits.
