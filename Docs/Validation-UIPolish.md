# UI polish verification

Recorded 11 September 2026 in `B:/Rogue/ProjectRogue`, Unreal Engine 5.8.2 on Windows. Scope: collection category panels, blessing-card containment and margins, square talent illustrations, and class-themed blurred tree backgrounds. Gameplay tuning and player progression data were not changed.

| Check | Result | Evidence |
| --- | --- | --- |
| Editor build | Succeeded | `Saved/Logs/Build-UIPolish.log` |
| Native regression automation | 26 passed, 0 failed, 0 warnings | `Saved/Validation/UIPolishNative/index.json` |
| External artwork import | 12 whole textures and 3 locked-state materials | `Saved/UIArtImportReport.json` |
| Editor, 1600×900, 100% text | 101 passed, 0 failed; 20 captures | `Saved/Validation/UIPolish/Editor1600/Report.json` |
| Editor, 1600×900, 135% text | 101 passed, 0 failed; 20 captures | `Saved/Validation/UIPolish/Editor1600Text135/Report.json` |
| Windows Development package | Succeeded; cook 0 errors, 0 warnings | `Saved/Logs/Package-UIPolish.log` |
| Packaged game, 2560×1440, 135% text | 100 passed, 0 failed; 20 captures | `Packaged/Windows/ProjectRogue/Saved/Validation/UIPolish/Packaged1440Text135/Report.json` |

The packaged report completed at 07:08:50 UTC. Its viewport and render target both measured 2560×1440, and its text scale measured 1.35. The packaged check count differs because fewer pre-existing preference files require a read snapshot. The behavior and artwork checks are the same.

## Behavior and visual coverage

The opt-in `RogueUIPolish` driver verifies full-panel click targets for all four equipment slots, including three empty equipped slots. Each category filters the real inventory view, returns to page one and preserves rarity, favorites and ordering. Clicking the selected category returns to All. Item, equipment, currency and talent fingerprints remain identical across these actions. Forge and run-inspection screens ignore category hitboxes.

All twelve textures and three muted-state materials load in the editor and packaged game. All 180 talent IDs map to distinct valid regions, sixty per character. All sixty nodes have click targets in each complete overview. Focused learned and alternative locked keystones use real purchased prerequisite paths; locked-node activation cannot spend currency or allocate a talent. Equipment inspection and pending blessing choices keep the run frozen and restore the expected screen on close.

Rendered captures were visually reviewed for all three background themes, square icons, grayscale locked states, rank badges, keystone details and graph boundaries. Full-tree overview retains every node; focus shows larger illustrations. The imported backgrounds remain softly out of focus while icons and connecting paths remain sharp.

The long Asphodel Legion, Shades of Styx and Ossuary Archers descriptions were reviewed at 100% and 135% text. Their current/next statistics fit above the accept buttons, descriptions have clear inner margins, and the square source artwork no longer escapes its diamond frame. Equipment panel images and labels also remain inset.

## Isolation and limits

These are synthetic functional and visual checks. The driver creates an explicit in-memory profile, generates fixture equipment, grants test currency and legally buys test talent paths. It does not represent a human playtest or new combat-balance measurement.

Existing `ProjectRogue_Profile_01.sav`, `ProjectRogue_Profile_02.sav` and player preference files were checked byte-for-byte around the rendered runs and preserved. Missing ordinary profile files were not created. No save reset was performed.

The original six UI textures remain as source artwork. Six new full raster assets and their exact built-in generation prompts are retained in `ArtSource/UI/talent-art-provenance.json`; all 180 subjects and atlas mappings are in `TalentArtPlan.json`.

Earlier gameplay and Ascension results remain in the unchanged historical `Docs/Validation.md`.
