# Equipment and forge

This document describes the current source behavior. It is a design and QA guide, not a record of completed validation. The full native API remains in [ImplementationContract.md](ImplementationContract.md).

## Collection and equipment

Equipment uses a left collection with forty square cells per page (eight columns, five rows) and a right character panel with a portrait, silhouette and eight worn positions: Weapon, Armor, Boots, Necklace, Belt, Gloves, Ring 1 and Ring 2. Empty positions have category illustrations; items show rarity, equipped/favorite badges and locks. Filters cover category, rarity and favorites, with Newest, Rarity, Slot, Name and Level sorting. Filtering and sorting preserve the saved collection order.

| Input | Behavior |
| --- | --- |
| Hover | Inspect complete item properties, protection state and equipment comparison. Scroll a long tooltip to read all properties. |
| Left-click | Select an item; click a ring position to choose the replacement hand when both are full. |
| Right-click | Equip to the appropriate position; a new ring fills an empty hand before replacing the chosen occupied hand. Already worn items stay in place. |
| Drag to an equipment position | Equip to that explicit position. Moving one worn ring onto the other swaps them. |
| Drag worn gear back to the collection | Unequip it; the primary weapon must remain worn. |
| Hover + L | Toggle lock. Locked items may be equipped, but cannot be salvaged or reforged. |
| Hover + F | Toggle favorite. Favorites are protected from salvage and may be reforged. |
| Escape / Tab during drag | Cancel the drag before closing or switching menus. |
| Character arrows | Browse that hero's own collection and equipment without changing the active gameplay hero. |

Incompatible drops do nothing. Other characters' weapon families are hidden; nonweapon gear has no invented class restrictions. All seven categories may drop under the existing overall gear-drop rules. The former equipped-panel category-filter interaction is superseded by the dedicated collection filter.

Hover tooltips retain full names, implicit bonuses, ordinary affixes, named powers and forge history. Their comparison uses the inspected character's gear and talents, includes weapon-specific attack factors once and labels temporary run powers as excluded. Ring comparisons name the intended replacement position. Tooltips intercept input over their opaque bounds so obscured items cannot receive equipment/protection actions.

The account owns shared Obols and reward receipts. Each character owns its own inventory, eight equipped item IDs, talent purchases and pending forge choice. There is no shared stash or transfer between collections. Equipment/forge browsing uses `CreateCharacterView(CharacterId)`, a detached nonpersistent view; mutations go to the owner by character ID and item GUID, then refresh the view. Editing an inactive hero does not change the active identity or its live stats. Closing equipment clears the cached view. Run overview equipment is read-only.

## Forge

The forge keeps the same collection on the left and an illustrated anvil on the right. Drag an unlocked item with ordinary modifiers onto the anvil, or select TO FORGE. Placement and removal are free and do not consume or transfer the item. Equipped items may be forged; their equipment position is retained.

Choose one ordinary modifier before the first payment. OUTCOMES shows the eligible types, value ranges and weighted chances. The displayed price is `20 + 3 × item level + 15 × rarity index + 25 × previous paid attempts`. Each payment permanently binds that modifier position, increments its paid-attempt history and saves the old/new offer. Subsequent attempts use the same position with no arbitrary attempt cap. Base bonuses, item identity, rarity and named power cannot be rerolled.

KEEP CURRENT and ACCEPT NEW resolve an already-paid offer without a second charge; keeping the old roll does not refund the attempt. Transaction IDs prevent repeated resolution. Failed persistence restores the pre-operation state. A saved waiting offer remains with its character after reload, protects its item and blocks active-character selection and every embark route until resolved. Browsing other gear or closing the menu remains possible.

Salvage requires confirmation and rejects equipped, locked, favorite or transaction-owned items. Its quote is `(item level + 2) × (rarity index + 1)` Obols.

## Data and save compatibility

`RogueTypes.h` preserves Weapon=0, Armor=1, Boots=2 and Amulet=3, appending Belt=4, Gloves=5 and Ring=6. Amulet displays as Necklace. Equipment positions 6 and 7 both map to Ring. Item GUIDs remain unique and one item cannot occupy two positions. The base catalog contains 27 identities: the retained 15 plus three belts, three glove variants and six rings. Existing Common/Magic/Rare/Unique/Legendary probabilities and named weapon powers remain unchanged.

`RogueSaveGame.h` uses version 6 in the existing `ProjectRogue_Profile_02` slot. A validated explicit v5 account expands every character's four worn positions to eight, leaving the new positions empty. Migration preserves inventory, original worn GUIDs, active identity, Obols, reward receipts, talent IDs/PaidCost, favorites, locks, reroll history and pending offers. It grants no items and resets no progress.

Before writing v6, migration saves the exact original bytes to `ProjectRogue_Profile_02_v5_backup` and reads them back for equality. A differing existing backup is retained and the new backup receives a GUID suffix. Invalid payloads, unsupported versions or failed backup/persistence protect the session from overwriting the profile. Historical `ProjectRogue_Profile_01` is untouched. Validation must use transient profiles or isolated fixture copies, never migrate the real player file as a test.

## Art and source ownership

The original whole RGBA images are [EquipmentExpansion.png](../ArtSource/GearUI/EquipmentExpansion.png) and [EquipmentInterface.png](../ArtSource/GearUI/EquipmentInterface.png). [provenance.json](../ArtSource/GearUI/provenance.json) records their generation prompts, original source paths, hashes and alpha measurements; [prompts.json](../ArtSource/GearUI/prompts.json) retains the prompt set. Both images are 1254×1254. No raster splitting, repainting or resampling is part of their import.

- EquipmentExpansion supplies three belts, three glove pairs, six rings, the three existing necklace identities and a lock illustration.
- EquipmentInterface supplies the anvil, character silhouette, seven empty category emblems and a lock emblem.
- [regions.json](../ArtSource/GearUI/regions.json) and `RogueEquipmentArtRegions.h` provide measured square source regions; subjects are not assumed to align perfectly to equal quarter-cells.
- `Scripts/import_gear_ui.py` imports the originals as `/Game/Art/GearUI/T_EquipmentExpansion` and `T_EquipmentInterface`, with nearest sampling, no mipmaps, no streaming and clamped edges. It records source hashes in `Saved/GearUIImportReport.json` when run.
- `RogueItemArt.h` routes the new gear and necklaces to the new atlas. Other ordinary bases retain `/Game/Art/Refinement/T_EquipmentVariants`; named weapons retain `/Game/Art/T_RogueRelics`.

`RogueInventoryCanvas.cpp`, `RogueForgeCanvas.cpp`, `RogueGearInput.cpp`, `RogueGearTooltip.cpp` and `RogueGearLayout.h` own presentation/input. `RogueProgression.cpp` owns validation, equipment, protected transactions and persistence. Including the retained talent-connection artwork, the two gear atlases bring the HUD's required artwork to twenty-one textures plus three muted talent materials.

## QA plan

Native coverage is defined in `RogueEquipmentTests.cpp`: `ProjectRogue.Progression.CharacterEquipmentTransactions` and `ProjectRogue.Progression.VersionFiveEquipmentMigration`, alongside the retained progression suite. Run these serially through the coordinated Unreal build/test process. Verify ring targeting/swaps and exact preview/stat agreement, duplicate-wear rejection, weapon unequip protection, inactive-character isolation, rollback, forge payment/resolution/reload, protected salvage and byte-identical v5 backup preservation.

The opt-in rendered driver requires `-RogueGearAudit -unattended`. Optional `-RogueGearScale=1.35` exercises larger text; `-RogueGearLabel=<label>` separates output beneath `Saved/Validation/GearAudit/<label>/`. It uses generated transient profiles, real rendered hitbox dispatch and processed simulated key/drag input, writing screenshots and `Report.json`. This does not establish physical OS gesture coverage or save-migration results.

Review fresh captures at the agreed resolutions/text scales for all eight positions, populated/empty collection pages, all character collections, readable scrolling tooltips, locks, both ring targets, the empty/populated anvil, outcome pages and paid choices. Include regressions for inactive pending offers blocking Enter/StartRun, reopening a refreshed run overview, tooltip input shielding, invalid/cancelled drops and read-only run inspection. Compare real profile bytes before and after automated runs. Record measured results separately after execution; no pass totals or release verdict are asserted here.
