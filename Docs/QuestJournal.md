# Quests and local achievements

The Quest Pedestal opens the production journal in sanctuary tab 9. Chapter I has
22 Shores of Styx objectives. Fallen Hoplite, Hecate, Atalanta and Keiana each have
eight character stories. Keiana retains `StyxWolf` as the character/save identity.

Two chapter roots and one story root per character begin revealed. Completing a
quest reveals its own node and directly connected neighbors in either direction.
Connections are discovery paths, never prerequisites: hidden objectives track
and can complete before their neighbors. Revealing a neighbor does not recursively
reveal another neighbor. The journal uses `RogueQuests::Present` to remove hidden
titles, icons, objectives, flavor, progress, targets and rewards. An undiscovered
node shows only its generic marker and position. The category counter displays
completed / total, and completed detail shows the obols already received.

## Tracking and scopes

`URogueQuestTracker` records general counters once per second and observes the
active-summon peak every playing tick. It takes a final snapshot before EndRun
clears encounters. GameMode's defeat hook counts actual
Shield Skeletons, Whirl Bats, skeletal archers, elites and Asterion. The shield
damage transition hook records shield breaks separately from enemy deaths.
Fruit objectives use actual pick/resist counters. Damage objectives use the run
report's actual damage by source category, rather than attack attempts.

Run snapshots carry stable run, map and character identities. The map resolver
recognizes ShoresOfStyx, including PIE prefixes, only outside the sanctuary;
sharing the same engine map with the hub does not grant run credit there. Best-run
objectives retain the greatest qualifying single-run value; cumulative objectives
add only the positive difference from the last observed counters in that run.
Finished or superseded run receipts prevent replay. Character stories match the
run's starting character, while chapter objectives are shared account-wide.

There is no quest acceptance step, quest purchase, or manual reward claim. A
completed objective grants 5–30 banked obols and its local achievement once.
Completion and reward share the same atomic save transaction. A failed write
restores the previous quest state and currency. Terminal snapshots remain in
memory for retry, even after returning to the sanctuary. A successful final
submission stops further result-screen writes. Partial counters checkpoint every
10 seconds; a crash can lose only progress since the last successful checkpoint,
not duplicate a committed reward. Completion produces a short announcement.

Quests start tracking prospectively after this update. Historic runs cannot be
reconstructed from older profiles and are not guessed. No active user save is
required for automated tests: unattended tracking is disabled unless explicitly
enabled with `-RogueQuestAudit`.

## Persistence

Profile version 11 adds account-wide quest state and Shady Dealer stock. Loading
a version 10 profile preserves shared gear, character loadouts, progression and
obols, writes a verified exact-byte `_v10_backup`, then atomically replaces the
profile with version 11. Older supported migrations still run in their established
order. Unknown versions or malformed quest/stock data block overwriting the
original profile. Detached character views copy account state; character switching
does not reset quests or dealer stock.

Quest definitions and achievement IDs are stable. `Config/QuestAchievementMapping.json`
lists all 54 mappings for integration tooling. Runtime gameplay uses the C++
catalog as its authority. Future chapters should add explicit stable map IDs and
catalog entries, extend the map resolver, and test isolation from Chapter I.
Future metrics must append to `ERogueQuestMetric`, preserving saved indices.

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

## Verification

**Latest native result:** CrossroadsBuild04 and Import02 completed, and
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
The manifest independently matches all 54 catalog IDs and 54 unique platform
IDs. None of these tests claim actual Steam integration.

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
