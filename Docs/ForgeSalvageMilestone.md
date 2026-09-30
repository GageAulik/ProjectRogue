# Forge salvage and scroll marker refinement

Status: implemented and verified on September 16, 2026. Native, editor and
packaged checks passed; Windows release `0.16.4-forge` is ready to play.

## Forge workflow

The forge has Reforge and Salvage sub-tabs and operates on the shared collection.
Its character navigation, portrait and name are removed. Equipment-screen
character browsing and the existing paid reforge transaction remain intact.
Legacy salvage entry points open the Salvage tab.

Hammer mode remains active across successful single-item actions. One intentional
click removes one eligible Common, Magic or Rare item without an extra dialog.
Unique and Legendary items require an individual confirmation tied to the exact
item GUID, name, rarity and current obol value. Bulk salvage never includes them.
Escape or right-click exits the Hammer or cancels its open confirmation. Leaving
Salvage or closing the menu clears that mode. Armed salvage does not equip, drag
or send an item to the reforge anvil, and a modal consumes input without acting
on an item behind it.

Common, Magic, Rare and Salvage All batches use the intersection of all current
slot, rarity and favorites filters across every matching page. Each button shows
the eligible count and exact obol return; an empty or unavailable batch is
disabled. Salvage All remains within those filters and within Common through Rare.

## Shared collection protections

All operations preserve items equipped by any character, favorites, locked
items, invalid items and items referenced by any character's pending paid
reforge offer. Quotes and commits resolve GUIDs in the canonical account
inventory, not a detached character preview. Uncommitted starter preview items
are not owned salvage targets.

Bulk execution revalidates the quoted eligible GUID set and value, then performs
one save. Changed eligibility or a failed save leaves inventory, character
references and permanent obols unchanged. A successful deletion refreshes
filtered views and clears obsolete selection, drag, tooltip and anvil references.
Paid reforge choices remain recoverable through their existing resume flow,
including choices created while inspecting another hero.

## Scroll indicators

Off-screen Power Scroll markers move continuously around the viewport perimeter,
including corners and overlap avoidance. Their arrows continue to point toward
the actual reward while marker positions separate for readability. The indicator
fades as its visible ground pickup takes over. These are presentation changes;
reward identities, logical positions, collection and the six-opportunity budget
stay unchanged.

## Executed validation

All destructive UI checks used generated transient accounts. Migration checks
used isolated copies of five backed-up profiles and verified the source files
were unchanged. No salvage check operated on the player's profile.

| Check | Result | Report relative to project root |
| --- | --- | --- |
| Final complete native suite | 171 passed, 0 failed, 0 not run | `Saved/Validation/Mastery/ForgeScrollNative02/index.json` |
| Copied-profile migration and reload | 5 of 5 passed; retained data, backups, reload and inputs exact | `Saved/Validation/Mastery/ForgeScrollNative02-CopiedProfiles.json` |
| Final forge UI, 1600×900 | 89 passed, 0 failed; 10 captures; zero text overflow | `Saved/Validation/ForgeSalvage/ForgeEditorFinal1600User/Saved/Validation/ForgeSalvage/ForgeEditorFinal1600/Report.json` |
| Existing equipment and reforge UI regression, 1600×900 | 200 passed, 0 failed | `Saved/Validation/ForgeLegacy02User/Saved/Validation/GearAudit/ForgeLegacy02/Report.json` |
| Final scroll-marker motion, 1920×1080 | 3,159 passed, 0 failed; 300 consecutive frames at 30 fps | `Saved/Validation/PowerScrollMotion/ScrollMotionEditor02User/Saved/Validation/PowerScrollMotion/ScrollMotionEditor02/Report.json` |

The native suite includes filtered salvage atomicity and shared protections,
stale quotes, overflow, forced save failure rollback, high-rarity confirmation,
and continuous marker corner/hysteresis and viewport checks. The forge audit
uses native rendered hitbox dispatch and processed input events. It verifies
one intentional ordinary-item action, real held-button suppression across
frames for both Common and bulk salvage, exact high-rarity confirmation,
modal input isolation, right-click/Escape cancellation, a filtered batch spanning
multiple pages, disabled Common salvage under Rare Armor filters, and recovery
of another character's paid reforge offer without changing the played character.

An earlier 1920×1080 forge pass also passed 78 checks with nine captures at
`Saved/Validation/ForgeSalvage/ForgeEditor1920aUser/Saved/Validation/ForgeSalvage/ForgeEditor1920a/Report.json`.
That pass predates the opaque confirmation panel, improved hammer cursor,
canonical selection fix and added held-button/filter regressions. The final
1600×900 editor run and 1920×1080 packaged run cover those changes.

The marker capture exercises a full camera circuit, nearby overlapping targets,
pause/resume, zoom, arena rebase, approach, collection and retreat. It verifies
edge containment, readable health/dodge/level/timer numbers, true arrow direction,
and immediate removal after collection. The maximum measured adjacent-frame
movement was 78.5425 logical UI pixels during this deliberately moving-camera
fixture. This is a bounded motion observation, not a claim that every individual
frame advances by the same distance. Rendered salvage and motion frames were
also inspected visually.

Reproduction commands after a matching editor build, with new unused labels:

```powershell
./Scripts/run_mastery_native.ps1 -Label ForgeScrollNative02
./Scripts/run_forge_scroll_render.ps1 -Label ForgeEditorFinal1600 -Width 1600 -Height 900
./Scripts/run_forge_scroll_render.ps1 -Motion -Label ScrollMotionEditor02 -Width 1920 -Height 1080
```

The runners preserve existing evidence and reject reused labels. Their explicit
isolated user directories account for the nested `User/Saved/Validation` paths.

## Preserved screenshots

These are unchanged copies of final editor captures, not edited mockups:

- [Salvage collection and batch controls](Images/ForgeSalvage-02-Salvage.png)
  — SHA-256 `3B737E3ACD14E0C06CF7069E573CB998C658D5F13388E28D300569E2853F957F`.
- [Individual Unique confirmation](Images/ForgeSalvage-04-UniqueConfirmation.png)
  — SHA-256 `D3DD47DEEAA53F0F804242FE869E02B51BAD77667688D5403B6449D6D247E244`.

## Shipping package 0.16.4-forge

Built successfully with `Scripts/build_spellcraft_shipping.ps1 -Label ForgeScrollFinal`.
The final release executable was then launched twice with isolated user directories:

- Packaged forge at 1920×1080: **89 passed, 0 failed**, ten captures,
  `Saved/Validation/ForgeSalvage/ForgeShipping1920User/Saved/Validation/ForgeSalvage/ForgeShipping1920/Report.json`.
- Packaged marker motion at 1600×900: **3,159 passed, 0 failed**, 300 consecutive
  captured frames, `Saved/Validation/PowerScrollMotion/ScrollMotionShipping1600User/Saved/Validation/PowerScrollMotion/ScrollMotionShipping1600/Report.json`.

Packaged confirmation and marker captures were inspected visually. Combined with
the final editor runs, both features were exercised at both review resolutions.
These scripted scenes freeze combat and use disposable inventories; they verify
interaction and presentation rather than combat balance.

Playable folder: `Releases/ChroniclesOfStyx-0.16.4-forge-Windows-x64/Play.bat`.
Shareable archive: `Releases/ChroniclesOfStyx-0.16.4-forge-Windows-x64.zip`.
The ZIP contains 34 runtime files, excludes saves and development metadata,
and passed CRC verification. Size: **462,100,119 bytes**. SHA-256:
`230fbc0b4eb93bf084e9738aed18cae100aaf5984f64e3695984c32b22ee8da2`.
Complete file manifest: `Saved/Validation/ForgeSalvage/ShippingPackage.json`.
