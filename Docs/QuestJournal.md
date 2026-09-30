# Quests and local achievements

## Character-first navigation — September 30, 2026

The top navigation uses stable category metadata. Fallen Hoplite, Hecate,
Atalanta and Keiana appear first, followed by Mastery. Chapters occupy a
separate right-hand group in chapter order. Its arrows select the next or
previous chapter window without shrinking or moving the character tabs.
At larger text sizes the chapter group shows one readable tab at a time;
normal text accommodates two. Q/E and controller shoulders follow this same
order, including chapters outside the current window, and bring the selected
chapter into view. Board controls and directional tile focus are unchanged.

The original category keys (Shores 0, characters 1–4, Mastery 5, Dunes 6), quest
IDs and persisted board assignments are unchanged. Tab actions accept complete
validated integer keys rather than one digit. Temporary Chapter III–VI metadata
exists only inside validation fixtures; no additional chapter or unlock ships.
Validation status and captures are recorded in `Validation-QuestBoards.md`.

## Connected discovery boards — September 29, 2026

The journal now places objectives on persistent, connected tile boards rather
than displaying sequential inventory-style pages. A fresh board reveals one
randomly selected, attainable starter in its central tile. Its starter and tile
assignments are saved once for the account; reopening the menu, changing
characters, starting a run, and reloading do not reroll them.

Chapter and character boards have distinct occupied-cell silhouettes. Mastery
objectives are split into compact themed boards, keeping related sources
together. Board arrows and indicators navigate these logical boards. Titles and
counts describe the displayed board; the footer still counts the entire catalog.
Recessed dark slots are undiscovered objectives, while unused cells remain bare
stone. Revealed unfinished icons are muted, completed icons are colored, gold
marks selection, ivory marks mouse hover, and cyan corners mark keyboard focus.

Discovery follows direct horizontal and vertical neighbors in the saved layout.
Completing any objective reveals itself and those neighbors immediately, even
if it was hidden or on a board never visited. Revealing an unfinished objective
does not reveal its neighbors. Eligibility, actual progress, requirements,
mastery unlocks and one-time rewards remain separate from discovery. Hidden
details still omit names, icons, objectives, progress and reward information.

Arrow keys/WASD or controller directions move focus across real tiles; Enter,
Space or controller A selects. Q/E or shoulder buttons change categories;
Page Up/Down or triggers change boards. Home or controller Y selects the current
board's suggested revealed objective. Escape/Tab and controller B close the
journal through the existing sanctuary flow.

Board persistence has its own revision, independent of achievement target
revisions. Migration preserves progress, completion, currency and platform
delivery receipts, plus objectives visible under the prior discovery layout.
Already played profiles can therefore legitimately show more than one revealed
objective. Invalid or future layouts are rejected without rerolling or replacing
their saves. Current rewards remain +0.25% run XP per unique completed quest;
the footer retains quarter-percent precision so the first completion shows
+0.25% XP instead of +0% XP.

The earlier seven-column pagination and multiple-root rules documented below
are historical and are superseded by this section. Focused native and rendered
verification for this change is recorded in `Validation-QuestBoards.md`.

## Ashen Dunes — September 27, 2026

Chapter II appends thirteen map-scoped objectives and a seventh category tab.
Existing categories 0–5 and all prior quest IDs keep their identities. The new
category covers Talos victories, four character completions, finite desert
discoveries, all four Scroll champions, six acquired Powers, clean boss play
and additional difficulty. New completions use the existing one-time obol and
achievement receipts, and the +0.25% run-XP bonus. See [The Ashen Dunes](AshenDunes.md)
for the complete rules and validation status.

An account's first recorded Shores victory unlocks the desert. Older valid
victory quest progress counts even if a multi-victory objective is unfinished.
The additive expedition completion receipt grants no currency or XP itself.
Desert results cannot advance Shores objectives; existing character/mastery
stories retain their original map scope.

## Mastery revision — September 15, 2026

The Quest Pedestal opens Quests in sanctuary tab 9. This revision introduced 222
objectives: 45 shared Shores of Styx quests, 12 stories for each of four
characters, and 129 masteries across four weapon powers and 39 acquired powers.
Keiana retains `StyxWolf` as her stable character/save identity. Existing quest,
character, power and platform achievement IDs remain stable.

The original six categories use a compact seven-column, seven-row icon grid.
Previous/next arrows, page counts and indicators reach the full catalog. The
right pane shows only the selected objective. A suggested revealed, unfinished
objective navigates to its own page when selected. The footer counts the entire
catalog, including other categories and pages: `Completed Quests: X of Y
(+Z% XP)`. Only the bonus is green. The original stone board texture uses
`QuestBoardBackground` with existing stone panels as a fallback.

Chapter/story roots remain a small introduction. All first-tier mastery
objectives are initially revealed so a player can intentionally pursue a build.
Completing a quest reveals itself and directly connected neighbors; this does
not recursively reveal the board. Discovery never gates eligibility. Hidden
objectives still track and can complete, but `RogueQuests::Present` withholds
their names, icons, descriptions, progress, rewards and upgrade details.

### Challenge design

Old trivial thresholds have been raised while retaining their stable IDs and
earned completion receipts. Examples include 500 cumulative kills, 2,500 kills
in one descent, 20 equipment pieces, 50 elites, 50,000/300,000 character damage,
and three to five boss victories. Only run starts remain immediate milestones.
Additional objectives cover substantial cumulative play, one-run trials,
starting difficulty, restricted acquired-power counts, no summoned allies,
limited enemy Life loss, and clean Asterion/Warden victories.

Ordinary mastery sources require 50,000 / 250,000 / 750,000 damage for tiers I / II
/ III. Tier I also requires five minutes of active survival. Tier II requires
five starting difficulty ranks and a finished run with 20% source damage share;
tier III requires ten ranks, 40% source share and a Warden victory.

Reactive sources use damage budgets appropriate to their trigger frequency.
Unbroken Oath requires 5,000 / 20,000 / 75,000 damage with 5% source share for
tiers II/III. Searing Brand requires 15,000 / 60,000 / 180,000 damage with 15% /
20% share. Retaliation, Ion Sparks and Funeral Rites require 25,000 / 125,000 /
400,000 damage with 20% / 25% share. Their survival, difficulty, completed-run and
victory requirements remain. These are initial tuning values informed by cast
frequency and health-damage limits; playtest pacing before treating them as
balanced.

Weapon mastery uses `Weapon.Bow`, `Weapon.Spear`, `Weapon.Staff` and
`Weapon.Sword`, displayed as Shoot Arrow, Spear Thrust, Staff Bolt and Sword
Slash. Independent powers use their exact `Power.<Id>` telemetry. Summoning
powers use their exact `Summon.<Id>` telemetry, including Alpha, Soul Harvest,
and each army formation. Actual health damage counts; shield absorption,
overkill, damage from unrelated sources and attack attempts do not.

Mastery I/II gate actual named upgrade choices through
`URogueDivinity::GetMasteryRequirement`. The detail pane resolves the concrete
upgrade name from the live power catalog, so it does not promise an upgrade for
a tier with no corresponding upgrade. Unlocks do not grant an upgrade
immediately; its normal parent-rank, run-level, exclusivity and offer rules apply.

Restrictions are evaluated only on a final run snapshot. Learning extra powers
late in a run, taking boss damage, or reducing a source's final damage share
cannot preserve an earlier provisional completion. Starting difficulty is
snapshotted; changing sanctuary purchases cannot alter an active run. Power
counts exclude the free weapon power and all passives. Summon and acquired-power
peaks are observed every playing tick. Enemy Life loss is rounded up for bounded
Life-loss objectives, and boss clean-fight rules count actual positive health
hits, not shield absorption.

### Permanent account reward

Every unique completed objective adds **+0.25% run XP** for every character.
The bonus is derived from completion receipts rather than stored as a mutable
counter: `1 + completedCount × 0.0025`. At all 222 completions it is +55.5%.
It multiplies subsequent normal run-XP awards alongside the existing hero XP
modifier and the 0.20.3 base award factor of 0.75, retaining the fractional
accumulator. The base award reduction is applied exactly once. It does not multiply permanent
character XP, direct grants of run levels, currency, damage or equipment.
Previous awards are never recalculated. Existing earned achievements receive
the bonus after migration; revisiting the board, changing character, reloading,
replaying snapshots and retrying platform delivery cannot award it again.

Existing 5–30-obol quest rewards remain. Local completion, the one-time reward
receipt and currency share an atomic save; a failed write restores both the
quest state and currency. The derived bonus consequently cannot be earned by a
failed completion transaction. Final snapshots queue for retry independently of
later runs. Cumulative metrics add only new values from the current run;
finished or superseded run receipts prevent replay. Conditional cumulative
victories credit their final qualifying run once.

### Save compatibility

Profile schema 12 calls `RogueQuests::MigrateState` before normal validation.
Catalog revision zero is validated against the frozen 54 original thresholds in
`RogueQuestLegacy.h`, not the edited live thresholds. Migration rejects malformed
or unknown receipts before changing any value. Existing completions move to the
new target and keep both their reward and external-delivery receipts, without
paying more obols. Unfinished progress is retained without completing an
objective merely because a target changed. An old active checkpoint is retired;
missing damage-source/restriction history is never guessed. Catalog revision one
validates against the live catalog. Future unknown revisions remain protected.
The original save is backed up through the existing profile migration workflow.

`Config/QuestAchievementMapping.json` lists all 222 stable mappings and the
+0.25% reward. Runtime C++ definitions remain authoritative. New saved metrics
append to `ERogueQuestMetric`; existing indices cannot move. Local tracking
continues to be disabled in unattended runs unless `-RogueQuestAudit` is passed.

### Focused verification

The existing quest suites cover discovery, map/run/character isolation, atomic
rewards, platform delivery, and terminal retries. The mastery revision adds:

- `ProjectRogue.Quests.CatalogMigrationPreservesEarnedRewards` for frozen-target
  validation, migration, retained receipts and rejection without mutation.
- `ProjectRogue.Quests.NamedSourceAndRestrictedRunMastery` for source identity,
  exact thresholds, final damage share, starting difficulty and victory.
- `ProjectRogue.Quests.CompoundConditionsAndAccountBonus` for late build changes,
  boss hits, unique completion counting, missing old telemetry and an ordinary
  first descent completing only an introductory minority of the catalog.
- `ProjectRogue.Quests.AccountBonusUsesRunXPPathOnce` exercises actual
  `AddExperience` calls: 400 one-point pickups yield 401 XP with one completion;
  the existing 1.5 multiplier combines once, fractional carry survives, permanent
  character XP stays separate, and fixed level grants remain fixed.

The opt-in `-RogueQuestMasteryAudit -unattended -ForceRes` rendered harness creates a fresh
transient profile for each scene and records 44 screenshots: fresh hidden,
revealed progress, completed reward, long mastery objective, earned upgrade,
Keiana's restricted-build detail, the last mastery page, Powers, Passives, Weapon Upgrades and helmet equipment, each at 2560x1440,
1920x1080, 1280x720, and 1280x720 with 135% text. It checks real screen-coordinate
page/suggestion clicks, all visible node hitboxes, viewport bounds, text overflow,
texture binding and byte-for-byte preservation of existing saves/preferences.
Capture filenames use measured viewport dimensions; the report records requested,
viewport and decoded PNG dimensions and requires all three to match. `-ForceRes`
prevents the desktop size from silently clamping the 1440p fixture.
Results go to `Saved/Validation/QuestMastery/<RogueQuestMasteryLabel>/Report.json`.

Current native validation: `Saved/Validation/Mastery/Native04/index.json` records
151 successful tests, zero failures and zero warnings, including all eight quest suites.
Render04 records 1,165 passed checks and zero failures across all 44 captures:
11 at 2560x1440, 11 at 1920x1080, and 22 at 1280x720 (normal and 135% text).
All PNG dimensions matched their requested resolutions. The completed and long
mastery details, earned upgrade, helmet equipment and weapon-upgrade pages were
also visually reviewed, including 720p with 135% text. The report is at
`Saved/Validation/Mastery/Render04User/Saved/Validation/QuestMastery/Render04/Report.json`.
Historical results below predate this revision.

## Future Steam integration

Steam is not initialized or contacted by this implementation. Local completion
works without any platform service. `IsLocalAchievementUnlocked` is the local
query. `DeliverQuestAchievements(IRogueAchievementSink&)` sends pending stable
IDs to an adapter and persists accepted delivery receipts separately from reward
receipts. Adapter failures leave deliveries pending and never repay obols.

A future adapter needs the game's actual App ID and published achievement
definitions matching the manifest. Configure hidden platform achievements to
preserve discovery. Steam's API stages each unlock with `SetAchievement` and
uploads with `StoreStats`; successful asynchronous confirmation must be handled
before the adapter reports an accepted delivery. See the official
[ISteamUserStats documentation](https://partner.steamgames.com/doc/api/isteamuserstats).

The sink must be nonblocking and idempotent. A Steam implementation can queue
requests and return false while awaiting confirmation, then return true on a
later delivery pass once confirmed. If the local delivery receipt cannot save,
the same stable ID may be offered again; this must never be treated as a second
reward. Reconcile already-unlocked platform IDs after stats become available.
No App ID, credentials, platform calls or fabricated Steam success are included.

## Historical Crossroads validation (54-quest catalog)

**Historical native result:** CrossroadsBuild04 and Import02 completed, and
`Saved/Validation/Crossroads/NativeFinal04/index.json` records **139 successful
tests, zero failures and zero not run**. Its summary divides that into 138 clean
successes and one success with an unrelated background connectivity-timeout
warning during the streaming test. All four quest suites, signed Life-offer
text, dealer transactions and the copied-profile migration audit passed. The
copied-profile audit covers all four supplied profile versions.

After the final summon-peak fix, Build05 succeeded and the focused
`QuestFinal05/index.json` run passed all four quest suites with no warnings or
failures. The extended terminal-retry test uses the real summon director: four
ghosts appear while an older result cannot save, the active pool falls to zero,
saving recovers, and the remembered peak completes Hecate's story without
crediting Keiana. Starting another run resets the peak. This focused run validates
the later change; it does not replace the full NativeFinal04 result above.

`ProjectRogue.Quests.HiddenDiscoveryAndCatalog` validates all catalog entries,
category counts, connected discovery graphs, hidden projections and out-of-order
completion. `RunCharacterAndMapScope` checks repeated snapshots, retired-run
replay, map/character isolation, best-run versus cumulative progress, shield
breaks and fruit decisions. `AtomicRewardsMigrationAndAchievements` checks a real
isolated v10 migration and exact backup, reward reload, destination-file lock
failure rollback/retry, and achievement adapter failures and delivery receipts.
`TerminalRetryPreservesLaterRuns` verifies ordered final-snapshot retries across
two characters' runs, duplicate terminal calls and recovery in sanctuary. The
signed-text test verifies numeric color spans without changing text or wrapping.
The manifest at that time independently matched all 54 catalog IDs and 54 unique
platform IDs. The current catalog and manifest contain 222 entries. None of
these tests claim actual Steam integration.

Earlier Native01 passed 136/137; its Fruit Tree reset fixture was corrected and
passed the focused Fruit02 run. NativeFinal04 supersedes those partial results.

**Latest rendered result:** Rendered02 passed **643 checks with zero failures**,
with 78 screenshots covering the actual menus and interactions at 1600, 1920 and
larger text. It verifies the corrected quest badges and signed Life-cost/gain
offers through production UI. Earlier Rendered01 found five badge text-bound
failures at 1600; the badges now reserve a full line at the minimum readable font
size. Long numerical objectives use a compact node percentage and retain exact
counts in their details. No new camera or mock menu was substituted for the
rendered review.

A later source review found that finishing another run during a failed terminal
save could replace the first pending result. The tracker now queues final
snapshots in run order, preserves each run's character identity and drains them
once saving recovers. The post-change terminal-retry regressions passed in
NativeFinal04 and QuestFinal05. Summon peaks remain associated with their current
run even when an older failed result delays persistence. Pending snapshots remain
in memory while disk writes fail;
an application exit during that failure cannot persist unsaved final progress.
