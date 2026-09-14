# Equipment and nearby interaction validation

Date: 2026-09-11. Unreal Engine 5.8.2, Win64 Development.

## Scope

The equipment screen now has a 40-cell paged collection and a right-side eight-slot loadout. Character browsing is independent of the active hero. This pass covers right-click equipment, real native drag input routing, ring replacement and swaps, hover locks/favorites, protected salvage, character-owned forge offers, item tooltips, and nearby object prompts. See [GearEquipment.md](GearEquipment.md) for controls, persistence rules and original art provenance.

## Verified results

- Editor and game targets built successfully; BuildCookRun completed successfully.
- All 36 native ProjectRogue tests passed, including character transactions, exact ring comparison, save durability, v5-to-v6 migration, stable nearby interaction focus, combat, talents and world streaming. [Native report](../Saved/Validation/NativeGearUI/index.json).
- The editor game at 1600×900 and 135% text passed 168 distinct rendered/input checks with zero failures. [Report](../Saved/Validation/GearAudit/Editor1600Large/Report.json).
- The packaged game at 1920×1080 and 135% text passed 167 distinct rendered/input checks with zero failures. [Report](../Packaged/Windows/ProjectRogue/Saved/Validation/GearAudit/Packaged1920Large/Report.json). Actual viewport and render-target dimensions both match 1920×1080.
- The packaged game at 1600×900 and 135% text passed 167 distinct rendered/input checks with zero failures. [Report](../Packaged/Windows/ProjectRogue/Saved/Validation/GearAudit/Packaged1600Large/Report.json). Actual viewport and render-target dimensions both match 1600×900. Both packaged runs produced 22 screenshots, with no reported text overflow.

The rendered driver uses generated transient profiles and actual rendered hitboxes, processed simulated mouse/key events, pointer movement, drag thresholds and release handling. It does not claim physical OS mouse gesture coverage or human balance playtesting. Migration is exercised separately with isolated real serialized save fixtures and byte-identical backup checks.

Fresh screenshots were inspected at full resolution for collection/equipment margins, all eight worn slots, enlarged item names, red/green comparisons, current/new forge offers, item art, right-edge tooltip placement, and prompts above their objects. The undersized equipped marker found during the first pass was enlarged. A temporary run announcement was moved beneath the timer when no boss bar is present to leave nearby reliquary prompts readable.

## Save and art preservation

Before work, all five existing packaged profile files were copied to `Saved/Backups/BeforeGearUI/Packaged`; hashes are in [profile-hashes.json](../Saved/Backups/BeforeGearUI/profile-hashes.json). Automated tests bypass ordinary profile loading and preserve the original save/settings bytes. The normal game migrates valid v5 data in the same Profile_02 slot and retains an exact original v5 backup; it does not reset progress or grant new equipment.

After all automated checks, the normal packaged game was opened for play. Its log confirms successful v6 equipment migration; `ProjectRogue_Profile_02_v5_backup.sav` matches the original 72,874-byte save hash exactly. The current save is 73,066 bytes, reflecting the added empty equipment positions. [Normal launch log](../Saved/Logs/Play-GearEquipment.log).

Both original whole RGBA atlases were imported successfully with source hashes unchanged. [Import report](../Saved/GearUIImportReport.json), [source and prompts](../ArtSource/GearUI/provenance.json). No generated atlas was raster-edited or resampled.

## Reproduction

Run native automation with `Automation RunTests ProjectRogue` and `-TestExit="Automation Test Queue Empty"`, unattended with NullRHI. Run visual checks serially with `-RogueGearAudit -unattended -RogueGearScale=1.35 -windowed -ResX=1600 -ResY=900` or 1920×1080. Quote the complete `'-RogueGearScale=1.35'` argument in PowerShell; otherwise PowerShell may split the decimal. Supply a unique `-RogueGearLabel=` for each output directory.

The first exploratory directory `Editor1600Text135` actually ran at 100% because of that argument split and contained pre-fix marker/fixture failures. It is historical evidence, not the accepted large-text run.
