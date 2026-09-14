# Ascension menus: implementation and validation

Validated 2026-09-12 local time (2026-09-13 UTC), WindowsEditor Development, UE 5.8. Menu evidence uses the successful `Build-Ascension-04` build. Later talent-only corrections do not alter these menu paths.

## Implemented controls

- Crossroads shrines offer exactly three distinct choices from the existing 16-offering pool. The teaching shrine has three fixed choices; procedural shrines vary their choices and retain an unconditional free option.
- The entire available offering card accepts a click. Keys 1–3 choose the corresponding card; Left/Right move the single focus and Enter accepts it. Unavailable cards show their actual cost/restriction and have no purchase hit target. Escape leaves without choosing. Hold Alt to inspect dotted-underlined terms without accepting an offering.
- Sanctuary Settings and pause Options share the compact illustrated panel. Master volume and Sound effects range from 0–100%; dragging, plus/minus buttons and Left/Right adjustment update settings immediately. Camera zoom, interface text, impact flashes and camera shake remain available. Restore defaults resets all six settings.
- Master and SFX gain affect UI sounds, combat, warnings and XP pickups, including sounds already playing. Zero mutes the relevant channel. Silent XP notes continue draining instead of accumulating for playback after unmute. Ordinary game settings save automatically.
- Blessing Upgrades uses original pixel-art reroll, banish and lock emblems with concise descriptions, current charges per run, next capacity and exact purchase costs. Purchases add permanent capacity for the displayed character; charges refill each run.
- Characters and Embark show the selected character's permanent level beside the name. Different characters retain independent levels.

## Rendered menu validation

The opt-in `-RogueMenuOverhaulAudit -unattended` subsystem runs against a transient profile in a separate `-UserDir`. Every run below completed **45 checks with zero failures**: **180/180 total**. All four foreground game processes exited cleanly.

| Viewport | Interface text | Report |
| --- | --- | --- |
| 1600 × 900 | 100% | [1600 normal](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1600NormalFinal/Saved/Validation/MenuOverhaul/1600Normal-Final01/Report.json) |
| 1600 × 900 | 135% | [1600 enlarged](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1600LargeFinal/Saved/Validation/MenuOverhaul/1600Large-Final01/Report.json) |
| 1920 × 1080 | 100% | [1920 normal](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920NormalFinal/Saved/Validation/MenuOverhaul/1920Normal-Final01/Report.json) |
| 1920 × 1080 | 135% | [1920 enlarged](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920LargeFinal/Saved/Validation/MenuOverhaul/1920Large-Final01/Report.json) |

Each run captures these seven real rendered states, checking zero text overflow and a fresh, nonempty screenshot file:

1. [Sanctuary Options](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920LargeFinal/Saved/Validation/MenuOverhaul/1920Large-Final01/01-Options.png).
2. [Blessing Upgrades](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920LargeFinal/Saved/Validation/MenuOverhaul/1920Large-Final01/02-Blessing-Upgrades.png).
3. [Character levels](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920LargeFinal/Saved/Validation/MenuOverhaul/1920Large-Final01/03-Character-Levels.png).
4. [Embark level](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920LargeFinal/Saved/Validation/MenuOverhaul/1920Large-Final01/04-Embark-Level.png).
5. [Three shrine offerings](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920LargeFinal/Saved/Validation/MenuOverhaul/1920Large-Final01/05-Three-Offerings.png).
6. [Shrine keyword definition](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920LargeFinal/Saved/Validation/MenuOverhaul/1920Large-Final01/06-Shrine-Keyword-Inspection.png).
7. [Paused Options](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Menu1920LargeFinal/Saved/Validation/MenuOverhaul/1920Large-Final01/07-Pause-Options.png).

The capture stages wait for the renderer before changing menus. The final screenshots therefore supersede the earlier `1600Normal-02` and `1600Large-01` runs, whose asynchronous capture timing mislabeled some states. Visual review confirmed the final offering and blessing layouts at both resolutions/text settings, plus all seven states at enlarged 1920 × 1080. Text, prices, restrictions and navigation remain readable without overlap; shrine focus is single and Hermes uses the correct school emblem.

Runtime assertions exercise native screen-coordinate hit regions, a held slider drag across rendered frames and release, true SFX zero, immediate changes to already-playing UI/warning/XP audio components, master mute, muted XP queue completion, one permanent charge purchase, three production shrine choices, all four card corners sharing the full-card region, disabled-card exclusion, Alt purchase blocking, a real movement-speed glossary lookup, duplicate-consumption prevention and paused simulation.

## Rendered talent validation

The final talent audits use `Build-Ascension-05` and the opt-in `-RogueTalentAudit -unattended` subsystem, with separate `-UserDir` locations and transient progression fixtures. All four final game processes exited cleanly: **3,933 passing checks, zero failures**.

| Viewport | Interface text | Passing checks | Report |
| --- | --- | --- | --- |
| 1600 × 900 | 100% | 984 | [1600 normal](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Talent1600Normal/Saved/Validation/TalentAudit/Final1600Normal/Report.json) |
| 1600 × 900 | 135% | 983 | [1600 enlarged](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Talent1600Large/Saved/Validation/TalentAudit/Final1600Large/Report.json) |
| 1920 × 1080 | 100% | 983 | [1920 normal](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Talent1920Normal/Saved/Validation/TalentAudit/Final1920Normal/Report.json) |
| 1920 × 1080 | 135% | 983 | [1920 enlarged](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Talent1920Large/Saved/Validation/TalentAudit/Final1920Large/Report.json) |

Every run exercises all **144 talents across four characters**, at fit zoom and 135% tree zoom: **288 native screen-coordinate press/release cases per run, 1,152 total**. Legal clicks add exactly one rank and spend one talent point without charging obols. Locked and maxed nodes reject allocation; the old Learn button is absent. All hover descriptions and rank badges pass the text-overflow check. A four-keystone build is reachable for every character within 50 earned points.

Additional assertions cover paid resets returning all spent points while preserving character XP, the requested six-available-of-twelve-earned counter, press-only behavior, release away from a node, duplicate release, drag and Alt allocation guards, read-only run inspection, and character selection through the compact arrow controls. Drag and Alt guards use explicit HUD state; this is not a claim of OS-level mouse/keyboard gesture coverage. Protected save/config snapshots remain unchanged by the isolated audits.

The runs capture **64 genuine rendered screenshots**: four-keystone builds, 6/12 point examples, rank tooltips, and run inspection for each character at all four viewport/text combinations. Representative final captures:

- [Hecate, six available points from twelve](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Talent1600Normal/Saved/Validation/TalentAudit/Final1600Normal/Hecate-SixOfTwelve.png).
- [Keiana, four coexisting keystones](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Talent1920Normal/Saved/Validation/TalentAudit/Final1920Normal/StyxWolf-FourKeystones.png).
- [Hecate, enlarged rank tooltip](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/Talent1920Large/Saved/Validation/TalentAudit/Final1920Large/Hecate-RankTooltip.png).

Visual inspection confirms one compact five-column, eight-row tree over the integrated goddess/temple illustration, readable learned/available/locked frames and rank badges, visible original icons for all characters, compact navigation, and clear floating tooltips at both text sizes. Fan-in tooltips explicitly join alternative prerequisites with “or,” matching the actual purchase rule. The final captures supersede the earlier separated-branch studies and initial unified audit.

## Native coverage

The [Ascension native report](B:/Rogue/ProjectRogue/Saved/Validation/Ascension-Native-02/index.json) records **99 successful tests, zero failures, zero not run**. [Execution log](B:/Rogue/ProjectRogue/Saved/Logs/Ascension-Native-02.log).

`ProjectRogue.Audio.VolumePreferencesPersistClampAndRestore` passes an isolated on-disk configuration round trip through the production settings setters/save/load paths, including combined gain, clamping, invalid numeric inputs, individual mute and persisted defaults. The fixture explicitly registers its temporary INI with UE 5.8's config cache, then unloads and reloads it; it does not read values back from the original settings object or alter the player's preference file.

The suite also covers the procedural three-offering distribution and reward paths. Existing effect IDs, magnitudes, durations and drawbacks remain unchanged by this UI/wording pass.

After the final any-of prerequisite wording correction and ranked-description clamp, `Build-Ascension-05` succeeded. The [focused final native pass](B:/Rogue/ProjectRogue/Saved/Validation/Ascension-Native-Final/index.json) passed all **21 progression and talent tests**, with zero failures or warnings. This includes unified-tree investment gates, rank purchases, serialized validation and link clearance.

## Copied save migration

Before opening a normal player profile, five byte-exact backup fixtures from both the development and packaged-user save locations passed the [native copied-profile migration audit](B:/Rogue/ProjectRogue/Saved/Validation/CopiedProfileMigration.json). These v6/v7/v8 files contain 18 character records and 613 item records in total (including historical copies). Inventory, equipment, difficulty, blessing capacity, forge state and rewarded-run receipts matched the expected serialized data exactly after migration and reload.

The current development profile has 25 historical talent purchases and receives its exact 2,400-obol refund once. The current packaged-user profile has no old talent purchases and retains all 1,041 obols. Every converted character starts at permanent level one with one available point. Reloading does not refund again. [Post-test hashes](B:/Rogue/ProjectRogue/Saved/Validation/CopiedProfileMigration-AfterHashes.json) confirm all five original saves and five backup files remained untouched during these isolated tests.

## Original artwork

The final talent scene is [AscensionTreeScene.png](B:/Rogue/ProjectRogue/ArtSource/AscensionMenus/AscensionTreeScene.png), generated with the built-in image tool and prepared at a native 480x300 pixel budget before crisp enlargement. Its [full prompt](B:/Rogue/ProjectRogue/ArtSource/AscensionMenus/UnifiedTree-Prompt.txt), original output and [nine-texture import manifest](B:/Rogue/ProjectRogue/ArtSource/AscensionMenus/ImportManifest.json) are preserved. The reference screenshot is retained only as art direction. Existing talent icons retain their original atlas cells; no third-party reference art is imported into the game.

## Scope of evidence

These are rendered WindowsEditor tests, not a new packaged tester build. The rendered shrine fixture shows the teaching shrine and a deliberately unavailable healing choice; other offering combinations are covered by native selection tests rather than screenshots of every permutation. Audio assertions measure live component gains and queue completion; they do not constitute a subjective mixing/listening assessment. The automated menu runs use temporary profiles and do not establish a normal user-profile migration or interactive restart result; record those separate checks below when completed.

## Normal player profile and visible game

After the isolated audits, the normal AppData profile was launched in the updated WindowsEditor game at 1600x900. The game logged a successful v9 migration and created `ProjectRogue_Profile_02_v8_backup.sav`. Its 87,187-byte backup has SHA-256 `C0C02AC35E035C6A712F60C44F7E84D57628FD70532B3B0DA1D43E97A4762C6A`, exactly matching the original profile checked immediately before launch.

The normal sanctuary loaded successfully. Opening Talents with T displayed Hecate's unified tree, the integrated goddess scene, and 1/1 available/earned points. No talent point was spent during this manual check. The game was left open in the foreground on this screen. The [actual player-profile capture](B:/Rogue/ProjectRogue/Saved/Validation/AscensionTesting/PlayerProfile-TalentTree.png) was taken using the game's F8 screenshot shortcut; the [launch log](B:/Rogue/ProjectRogue/Saved/Logs/Ascension-User-Game.log) records migration and capture.
