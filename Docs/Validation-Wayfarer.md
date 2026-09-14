# Wayfarer validation — September 11, 2026

## Delivered behavior

- Compact imported health/portrait/dodge art, a small timer, thin XP line and circular minimap. Combat no longer shows the old character/location and god/counters panels. Build information remains in Tab.
- Two sequential dodge charges, B cursor aiming, independent keyboard movement, 10% slower normal movement and reduced recurring healing. Existing stamina modifiers improve charge recovery.
- Rime Ward fully absorbs one hit after its longer uninterrupted recharge. The consumed hit starts a fresh recharge.
- Very rare Odyn's Lightning Bolt defeats all existing hostiles, including bosses and offscreen enemies, removes hostile attacks, and awards deaths and loot once. It preserves allied units and existing pickups.
- The Exiled Wolf is a fourth playable character with a sword, ordinary/unique/legendary weapons, 60 connected talents and six keystones. Extra melee attacks shorten the interval between independent strikes for both melee characters.
- The wolf is a quadruped and grips the leather handle of a straight sword. Final portrait, all 20 measured animation frames and relevant talent illustrations follow this correction. Source PNGs were imported whole with their native alpha.
- Tab powers have padded, explicitly clipped content. Enlarged reading uses one power per page. Character selection fits four portraits and descriptions; equipment and talent details are included in visual checks.

## Native results

`Saved/Validation/WayfarerNative-Final/index.json`: **57 passed, 0 failed, 0 skipped, 0 warning results**. Covers real combat actors, sequential recovery, 2/N melee cadence, terrain blocking, all wolf keystones, Ward consumption, healing, enemy animation reactions, logical minimap density/consumption/rebasing, lightning reentrant boss/trial rewards, save compatibility, all talent purchases and equipment transactions.

The initial animation fixture incorrectly used the visual sprite as its actor root, letting visual anchor changes masquerade as gameplay motion. The corrected fixture uses the same separate scene root as the actual characters and additionally asserts animation leaves actor location unchanged. Runtime animation assertions remain intact.

## Rendered results

`Saved/Validation/Wayfarer/Standard-01/Report.json`: **363 checks passed, 0 failed**, 38 captures at 1600×900, normal reading scale. Visually inspected the HUD, all Hades pages, four-character selection, wolf attack, tree, long keystone, equipment tooltip, Ward states and lightning.

`Saved/Validation/Wayfarer/Large-Verified/Report.json`: **562 checks passed, 0 failed**, 68 captures at 1920×1080 and 135% reading scale. Covers all eight schools, all three Tab sections, the longest wolf keystone, and actual B/D/Tab controller input including cursor projection, movement independence, menu transitions and restored automatic capture. Enlarged character descriptions, long power text, equipment tooltip and keystone panel were visually inspected.

The earlier enlarged run exposed a validation-only cursor override: the harness held the controller tick and forced a visible cursor. The final input fixture enters and leaves Tab through real key events before checking automatic play; the original hidden-cursor assertion and all input assertions pass without altering production cursor behavior.

These are controlled transient fixtures using real gameplay APIs and rendered hitboxes; they are not claims of human playtesting or a naturally completed run. They do not measure long-session balance or stress performance.

## Preservation and assets

The profile's SHA-256 before validation was `8A740339CBEEA0CFBF53D120EB616921F3001490E9B7908D751036F945E7FB4E`. Rendered checks compare existing player profiles, backups and settings byte-for-byte, including the older packaged game's files.

Asset source, generated-file provenance and art briefs: `ArtSource/Wayfarer/README.md`. Whole-image alpha/hash import report: `Saved/WayfarerArtImport.json`. Measured animation isolation: `ArtSource/Wayfarer/WolfFrameMeasurements.json`.

Local compile log: `Saved/Logs/Build-Wayfarer.log`. No new distributable package was created.
