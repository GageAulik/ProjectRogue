# Fixed talent layouts and mandatory arrows: validation

Validated 2026-09-12 local time / 2026-09-13 UTC with WindowsEditor Development, UE 5.8. [Build 2 succeeded](B:/Rogue/ProjectRogue/Saved/Logs/Build-TalentArrows-02.log). The [layout specification](B:/Rogue/ProjectRogue/Docs/TalentLayoutRevision.md) records the four authored arrangements, sixteen source/target pairs and save compatibility rule.

## Results

- **23/23 focused native tests passed**, with zero failures: [native report](B:/Rogue/ProjectRogue/Saved/Validation/TalentArrows/Native01/index.json), [execution log](B:/Rogue/ProjectRogue/Saved/Logs/Native-TalentArrows-01.log).
- **2056/2056 rendered assertions passed** across two representative viewport/text settings. Each run covers all four characters, 144 unique talents, 288 native node click cases and 24 fresh screenshots: **576 node click cases and 48 screenshots total**.

| Viewport | Interface text | Result |
| --- | --- | --- |
| 1600 × 900 | 100% | [Normal01: 1028 passed, zero failures](B:/Rogue/ProjectRogue/Saved/Validation/TalentArrows/NormalUser/Saved/Validation/TalentAudit/Normal01/Report.json) |
| 1920 × 1080 | 135% | [Large01: 1028 passed, zero failures](B:/Rogue/ProjectRogue/Saved/Validation/TalentArrows/LargeUser/Saved/Validation/TalentAudit/Large01/Report.json) |

## What the checks establish

The geometry test verifies four distinct occupied-cell layouts, no overlapping nodes, exactly four mandatory arrows per character, two endpoints per arrow, vertical downward alignment across a vacant row, sufficient visible arrow area and clearance from all icons and their rank plaques. It rejects the former horizontal/routed connection geometry.

For each of the sixteen arrows, production purchase tests independently establish that sufficient tier points cannot bypass a missing or partly ranked source, and a fully ranked source cannot bypass missing earlier-tier points. Both requirements together permit a purchase. Unlinked nodes require only their global earlier-tier gate, and their funding can come from multiple columns. Four representative source/target pairs check complementary mechanics without snapshotting all talent names, values or graph cells.

The frozen v9 fixture uses **Point First**, previously a tier-zero entry and now behind a tier-four gate. An existing rank with no rules marker survives loading, saving and reloading with the same XP, earned/spent/available points, currency and effect. Buying another rank first fails under the new gate, then succeeds after legal current investment; the resulting current-rule receipt reloads intact. Existing malformed-save tests still reject over-budget, over-rank, foreign and self-funded current-rule allocations.

The rendered audit exercises AHUD screen-coordinate press/release targets at fitted and enlarged tree zooms. It verifies one legal rank per click, blocked purchases, duplicate-release prevention, Alt/drag guards, run inspection, paid reset, character selection, available/earned counters and bounded descriptions. Additional minimum-zoom checks confirm that each rank plaque remains clickable and its hit region does not intrude into the next row's icon.

Each character has both `-ArrowSourceRequired.png` and `-ArrowReady.png` captures, plus the existing four-keystone, six-of-twelve, rank-tooltip and run-inspection frames. The audit holds each UI state until its screenshot is rendered. Visual review covered all four normal full trees and enlarged requirement/ready examples; arrows are separated from icons, point and source requirements are independently readable, and text/rank badges remain inside their bounds.

Examples: [Hoplite, source missing](B:/Rogue/ProjectRogue/Saved/Validation/TalentArrows/NormalUser/Saved/Validation/TalentAudit/Normal01/FallenHoplite-ArrowSourceRequired.png), [Hecate, both requirements met](B:/Rogue/ProjectRogue/Saved/Validation/TalentArrows/LargeUser/Saved/Validation/TalentAudit/Large01/Hecate-ArrowReady.png), [Keiana, enlarged requirements](B:/Rogue/ProjectRogue/Saved/Validation/TalentArrows/LargeUser/Saved/Validation/TalentAudit/Large01/StyxWolf-ArrowSourceRequired.png).

## Reproduction and limits

Run the focused native filters `ProjectRogue.Progression` and `ProjectRogue.Talents`. The rendered subsystem uses `-game -unattended -RogueTalentAudit -RogueTalentLabel=<fresh-label> -RogueTalentScale=1` or `1.35`, a separate `-UserDir`, and explicit viewport dimensions. Its report and screenshots are under that user directory's `Saved/Validation/TalentAudit/<fresh-label>`.

Automated profiles are transient; persistence tests write uniquely named disposable slots. Protected-file assertions pass in both rendered reports. Original user/project profile backups and their matching source/backup SHA-256 values are preserved in the [pre-revision manifest](B:/Rogue/ProjectRogue/Saved/Backups/Before-TalentArrowRevision/Manifest.json). Both real source files remained byte-identical after the automated tests and the normal game inspection: [post-validation hashes](B:/Rogue/ProjectRogue/Saved/Validation/TalentArrows/PostValidationSaveHashes.json).

These results cover the editor build, not a packaged release or a subjective gameplay/balance assessment. Native AHUD input is exercised directly; the drag and Alt guards use explicit HUD state and do not claim OS gesture coverage. Older Ascension/Refinement/UI audit purchase helpers now follow full-source and tier rules, but their unrelated historical UI expectations were not rerun or re-certified by this pass. Normal player-profile inspection is recorded separately below.

## Normal player-profile inspection

The normal game was opened with the player's existing profile and inspected in the foreground. Hecate retained First Flame at **1/5**, with **0/1** talent points available/earned, matching the prior allocation. No points were allocated during this check. An actual 1920 × 1080 F8 capture records the [player's talent screen](B:/Rogue/ProjectRogue/Saved/Validation/TalentArrows/PlayerProfile-TalentTree.png); [game log](B:/Rogue/ProjectRogue/Saved/Logs/TalentArrows-PlayerGame.log). Both profile hashes still matched their pre-revision values afterward. The game was left open on this screen for the user.
