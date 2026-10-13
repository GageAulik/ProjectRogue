# Chronicles of Styx 0.32.0 — A new look for Styx

Windows x64 Shipping playtest — October 13, 2026

## Characters

- Atalanta has refreshed archer artwork, a shorter braid and a calmer idle.
- Hecate floats with a new silhouette and flowing spellcaster animation.
- Hoplite has revised armor, shield and spear poses with clearer weapon grips.
- Keiana has a stronger wolf silhouette and a larger sword.

All four characters use the new artwork in gameplay, Campfire previews and
portraits. Each has updated idle, movement, attack, dodge, hit and death poses.
The character-art update retains their existing stats, weapon rules and combat
timing.

## Campfire and lobby

- Repainted the lobby background with clearer pixel clusters while keeping its
  asymmetric refuge layout, service locations and fixed camera.
- Replaced the stone-ring fire with the approved bright flame and crossed
  burning logs. Eight flame poses animate above a stationary log base, with
  matching fire artwork and timing in the lobby and Campfire menu.
- Updated Campfire's ornate Styx border, crimson heading and neutral diamond
  frames around Life, Stamina, Dodge and Innate traits.
- Character previews remain separate from **Select**. A pending Forge choice
  must still be resolved before changing characters or departing.

## Menus and Settings

- Added matching pixel-art headings, restrained bronze rails and clearer button
  spacing across preparation menus, equipment, services, run inspection and
  Results. Reading surfaces are black with light text.
- Equipment frames show each item's actual rarity. Focus strengthens that rim,
  and equipped items retain a separate badge. Character traits use neutral
  frames. The existing full Power, upgrade and Evolution paintings remain.
- Removed redundant inner decoration and unnecessary single-page collection
  arrows. Long button labels have more space around their end ornaments.
- Settings expands into nine categories: **Gameplay**, **Loot Filter**, **Controls**,
  **Accessibility**, **Display**, **Graphics**, **Audio**, **Text** and
  **Playtest data**. Existing audio, combat-number, text-size and reporting
  controls remain available.
- Rebind keyboard controls for movement, dodge, interaction, manual aim and menu
  shortcuts, with conflicting or reserved keys explained before a change.
  The new rarity-based Loot Filter hides ground equipment labels only; items
  remain visible and collectible.
- Adjust cursor size from 75–200%, enable cursor highlighting and choose cursor
  confinement. Display settings offer supported resolutions, window modes and
  VSync, with a 15-second **Keep changes** / **Revert** confirmation. Unconfirmed
  display changes also recover after an interruption.
- **Reset** affects the current Settings category, without changing reporting
  consent or progression.

## Shady Dealer

- **Refresh** now lets you spend **50 permanent obols** to replace the current
  stock, including sold offers. Purchased equipment stays in your collection.
  If saving fails, both stock and balance remain unchanged.
- The existing free stock rotation remains: complete a descent lasting at least
  **two minutes**, with either **40 kills or a victory**. Victory still requires
  the two-minute minimum. Reopening the Dealer alone does not refresh stock.

## Starting the build

1. Extract the **entire ZIP** to a folder. Keep all included files and folders
   together; do not launch from inside the archive.
2. Open **Play.bat**, or launch **ProjectRogue.exe** directly. Unreal Engine does
   not need to be installed. Play.bat starts a 1600×900 window.
3. If a graphics-related launch problem occurs, try **Play-DX11.bat**.

If Windows reports a missing Microsoft Visual C++ runtime, run the included
`Engine\Extras\Redist\en-us\vc_redist.x64.exe`.

## Known limits

This remains an early playtest. The fixed camera and coarse pixel treatment are
intentional; the lobby background is a painted image. Foreground scenery can
partly obscure a character during movement.

Visual checks cover selected engine scenes, resolutions and enlarged-text
layouts. They do not establish that every menu, description or scene arrangement
is flawless. Full expeditions, human keyboard/controller use, audio and
performance across different hardware still need playtesting. These checks do
not establish a new performance or combat-balance improvement.
