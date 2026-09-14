# Ascendant gameplay and inspection pass

September 12, 2026. Current development version: **0.10.0-ascendant**.

## Implemented scope

- Sword, spear and summon melee strikes hit every eligible enemy once, at the same damage before each target's defenses. Terrain and the actual attack shape still apply. Radial/vine/bird effects no longer stop at arbitrary candidate counts. Ranged projectile, pierce and chain rules remain.
- Existing melee-only target and chain rewards now grant damage, attack speed or range. Stored identities and character progress are preserved. The same conversion drives equipment calculations, comparisons and descriptions; fixed-family melee forging excludes equivalent replacement effects.
- Ground summons route, retarget and regroup while retaining their health, lifetime and identity. Ghosts retain phasing.
- Earthsplitter is a real named sword with separate basic-attack damage and post-pool range factors, a wider sweep and slower attack cycle. Packwarden's Bond is a real named necklace, limiting Alpha wolves to two while doubling their damage and multiplying their health by 2.5. Other summons are unaffected. Both have original transparent item art, ordinary drop/equipment/forge integration and save/load coverage.
- Shield defenders, lane controllers and rally commanders have distinct tells, active effects and recovery opportunities. Ordinary enemies, elites and the Warden receive stronger fixed tuning. Elite/boss rewards improve through the existing single death path.
- Dotted keywords share a canonical glossary. Holding Alt captures the first eligible hovered source, keeps its character context and position, and allows nested definitions. Releasing Alt clears inspection and drains mouse input. The B aim preference is preserved; underlying purchases, equipment changes, forging and blessing selection are blocked during inspection.

The approved prompt is `Docs/AscendantCombatPrompt.md`. Mechanical details are in `Docs/UnlimitedMelee.md` and `Docs/CompanionAndEliteTactics.md`. Interface behavior is in `Docs/KeywordInspection.md`; terminology is maintained in `Docs/PlayerFacingLanguage.md`.

## Verified results

| Check | Result | Evidence under the project directory |
| --- | --- | --- |
| Final development editor compile | Passed | `Saved/Logs/Build-Ascendant-04.log` |
| Complete native regression suite | **73 passed, 0 failed, 0 warnings** | `Saved/Validation/Ascendant-Native-02/index.json` |
| Final rendered combat fixtures, 1600 × 900 | **224 checks passed; 10 captures** | `Saved/Validation/Unbound/Standard-Final/Report.json` |
| Equipment/forge interactions, 135% reading scale | **169 checks passed; 22 captures** | `Saved/Validation/GearAudit/Ascendant135/Report.json` |
| Final rendered keyword traversal, 135% reading scale | **121 checks passed; 11 captures** | `Saved/Validation/KeywordAudit/Reading135-Final/Report.json` |
| Final rendered keyword traversal, 100% reading scale | **121 checks passed; 11 captures** | `Saved/Validation/KeywordAudit/Standard100-Final/Report.json` |

Native coverage includes 48-enemy sword and spear crowds, duplicate and terrain controls, 390-target power areas, projectile behavior, summon routing and mixed armies, real unique-item stats/persistence, elite phases/rewards, converted crafting, keyword matching and input cleanup. The initial integration failures were test pointer types, an old captain damage expectation, and an excessively strict floating-point comparison; the final native run above has no failures.

The rendered drivers use transient profiles, actual runtime methods, measured live hitboxes and processed simulated input. They verify layout and interactions without claiming a human balance playthrough or physical OS Alt-key testing. Original PNGs were inspected for weapon/minion presentation, elite geometry and equipment/text margins. Visual review prompted a tighter definition layout, relocation of its help text away from the pinned source, and improved timer/announcement contrast against bright marble. The complete native run preceded these final presentation-only refinements; the final rendered runs exercised the rebuilt interface and combat fixtures.

## Player data

The ordinary profile remained unchanged through the completed checks. SHA-256 of `Saved/SaveGames/ProjectRogue_Profile_02.sav` before work and after the completed audit runs:

`ACF630D2E596F141C5E4E18AD08D1E6812E19FF4835CAAE8DEBABFF8F618711E`

Rendered drivers also compare the existing packaged profiles and settings without modifying them. Save/load regression tests use isolated temporary slots. No distributable archive was created for this request.

## Final presentation check

Completed at 100% and 135% reading scale with 121 checks passing in each run. The final compact child panels keep the original gear, forge, talent, blessing or Tab source visible, place navigation help inside the child footer, and retain readable clipped keyword fragments across wrapped lines. Nested navigation and return-to-parent were exercised through live painted hitboxes. The ordinary profile hash above still matched after both runs. All 224 combat checks also passed on the final binary.

The normal game was then launched with the existing profile, showing Keiana in the sanctuary, and its window was explicitly brought to the foreground. Startup log: `Saved/Logs/Play-Ascendant.log`.
