# 0.20.3 progression verification

Date: September 26, 2026. Evidence: `Saved/Validation/Progression203`.

## Rules

- Permanent character next-level costs are rounded `200 × 1.067^(level − 1)`.
  The cumulative level-50 threshold is 68,633 XP versus 34,300 previously.
  This doubles the full progression budget approximately; it is not a uniform
  doubling of every level interval or a guarantee about elapsed play time.
- Ordinary run XP awards receive a single 0.75 factor. Hero XP modifiers and
  the 0.25% per completed quest bonus still apply, with fractional carry.
  This implements the user's correction to **25% less**, not 75% less.
- Run-level thresholds, direct Fruit Tree levels, and end-of-run permanent
  participation rewards retain their previous rules.
- Save schema 13 maps v9–v12 character XP by old level and proportional
  progress before current talent validation. Existing levels, talent budgets,
  identities, equipment, wallets and receipts remain intact. Invalid old XP
  is rejected. An exact old-save backup precedes the existing atomic commit.

## Checks

Editor compilation succeeded (`Editor01.log`). The existing unrelated
`RogueArtPreviewAudit.cpp:110` C4701 warning remains.

Focused native checks cover every permanent level threshold, growth rate,
level cap, character isolation, talent spending/reset, all supported historical
XP schemas, fully spent talents, partial progress, backup bytes, invalid old
XP, repeated migration, duplicate receipts, ordinary and bonus run XP,
fractional pickups, fixed Fruit Tree levels, magnets, final crystal collection
and the six-Power-Scroll reward flow. All fixtures use temporary profiles.

All 15 focused native tests pass across `Native01/index.json` and
`Native02/index.json`. The first run passed 14 tests; the remaining v9 migration
fixture incorrectly required the inventory order to survive the established
shared-inventory consolidation. The corrected test sorts copies by saved item
GUID for v9 only, still comparing every field, and passes on the targeted rerun.
Runtime migration was unchanged by that fixture correction. The updated editor
compiled successfully (`Editor02.log`). No real player profiles were used.

Shipping build, cook, stage and archive completed successfully (`Shipping.log`),
using a new archive at `Saved/Archive-Progression203-20260926/Windows`.
Source and configuration hashes were unchanged throughout the build.

The release is `Releases/ChroniclesOfStyx-0.20.3-progression-Windows-x64.zip`.
`Package.json` records 34 runtime files, all required runtime dependencies and
notices, a successful ZIP CRC check, and no private saves or development files.
Four development metadata files were excluded. The ZIP is 466,359,599 bytes;
SHA-256: `88fbb4ee19421d3c6fe316e099c0cb7d9a3b0d73f7c1ac9207d62069a24bede4`.
The launcher prefers this version and retains prior releases as fallbacks.

The packaged game was not launched, as requested. No visual assets changed;
this pass used focused gameplay and migration tests, not a new full-run balance
simulation or visual audit.
