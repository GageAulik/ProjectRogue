# 0.20.1 balance release verification

Date: September 25, 2026.

The implementation was coordinated with **Log playtest balance results** and
frozen before release validation. This build includes its reduced starting
basic-attack damage, stronger rarity-scaled weapon upgrades, uncapped positive
attack speed, shared Power Echo rules, and uncapped armies. See
[patch notes](PatchNotes-0.20.1.md) and
[balance design](Balance-Echo-Uncapped-Armies.md).

## Audit repair

The first targeted native run passed 23 of 25 tests. Older class and evolution
fixtures still expected previous weapon damage, extra staff projectiles, summon
bonuses, and immediate full deployment of a second maintained army.

Review also found a real defect: specialized ground Echoes omitted the original
target's Flashover/Brittle bonus and could reevaluate Power damage bonuses later.
Ground Echoes now capture source damage and Echo scaling per original target.
The transient records use weak references and do not change saves. Repeated hits
retain normal target resistance resolution, cannot hit an additional target,
and cannot add statuses or recursively Echo. Tests include mixed targets, status
expiry and gain, changed player bonuses, nonzero resistance, and universal Echo
deduplication.

## Verification results

- Editor compilation passed after runtime changes (`Editor02.log`) and after
  the final test-only timing correction (`Editor03.log`). The existing
  `RogueArtPreviewAudit.cpp:110` C4701 warning remains unrelated to this pass.
- **25/25 targeted native tests pass**, with no warnings. `Native01/index.json`
  records the initial 23 passes; `Native02/index.json` records the five affected
  reruns; `Native03/index.json` records the corrected ground-spell fixture's
  final pass. The last correction moves a new test target until after the
  original ice eruption ends. `NativeFinal.json` consolidates the latest result
  for each test rather than hiding earlier failed runs.
- Windows x64 Shipping compile, cook, stage and archive passed (`UAT02.log`).
  No gameplay source changed after that archive; the final edit affects only
  an editor automation fixture.
- The actual Shipping executable passed **253/253 off-screen runtime checks**
  at 1600 x 900. Its audit covers weapon crowd damage, mixed armies, Packwarden's
  Bond, elite warnings/attacks, Earthsplitter effects, cleanup and protected
  player files. Eleven screenshots were written; the army and open-ground
  Earthsplitter scenes were visually reviewed. Evidence:
  `ShippingUser/Saved/Validation/Unbound/Balance201/Report.json`.

Evidence paths above are relative to `Saved/Validation/Balance201`.

The five copied profile fixtures from save versions 6, 8, 9, 10 and 11 passed
migration checks in the first native run. Inventory, currencies, receipts and
other retained data matched; backup/reload checks passed and input files stayed
unchanged.

## Release package

`Releases/ChroniclesOfStyx-0.20.1-balance-Windows-x64.zip` contains 34 runtime
files (466,321,738 compressed bytes). The ZIP CRC passed; required cooked
content, runtime prerequisites and notices are present. No player saves,
source files, logs or development metadata are included. `Package.json`
records the file manifest and hashes, and the audited Shipping executable's
hash matches the release copy. Older releases remain available.

ZIP SHA-256:
`176250275f4efc2453994c01ce08b447658e53f21ef84b3c16de606070fcbc7c`.

## Scope and limits

This is focused engineering verification, not a full human playthrough or a
multi-seed balance study. Those broader balance matrices remain deferred to
playtesting. Technical limits on queued Echo events and simultaneous ground
effects remain; extreme event pressure can still omit an Echo. The new ground
capture follows the existing shared Echo limit of 384 targets per event.

The release uses existing artwork and preserves stable gameplay/save IDs.
Normal gameplay is not opened as part of this release task.
