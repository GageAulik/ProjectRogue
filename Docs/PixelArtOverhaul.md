# Entire-game pixel-art overhaul

Status: production art integrated and validated on 2026-09-12.
The approved reference is
`ArtSource/ArtDirection/Keiana-Pixel-Style-Approved.png`. Previous illustrated
assets remain preserved as source; staged art is not complete until imported and
reviewed in the game. No full-screen pixelation filter substitutes for asset work.

## Shared authoring standard

- Retain orthographic pitch -50/yaw -45 and common ground axes. Keep gameplay,
  collision, timings, saved IDs and names intact. Keiana remains a natural gray
  quadruped holding a straight sword by its handle.
- Aim for a normal character about 32 logical pixels tall at the existing world
  scale (approximately 3–4 world units per visual pixel). Large bosses and scenery
  receive proportionate resolution; do not make their pixels arbitrarily larger.
- Connected square pixel clusters, stepped contours, broad flat shadow/highlight
  regions and restrained palettes. About 12–20 colors per character/object;
  distinct divine colors and gameplay cues remain recognizable.
- Re-author raster imagery with the built-in image tool. Preserve raw generations
  and prompts under `ArtSource/PixelOverhaul/<track>/`. Cleanup and atlas packing
  use the established authorized sprite workflow. Keep source originals intact.
- Character animation retains every clip and frame; remeasure source bounds and
  feet/pivots when poses change. Review idle, movement, attack and death sequences.
- UI frames and icons use comparably deliberate coarse shapes. Keep live text
  legible, nine-slice borders intact, cursor/input behavior and layouts unchanged.
  Never replace live text with generated lettering.
- Individual birds remain small readable wing silhouettes. Effects use clear
  low-resolution crests, bolts, bursts and impacts with controlled transparency.
  Cast-progress telegraphs continue to match actual attack geometry and timers.
- Preserve true alpha, remove light matte fringes, pad atlas cells, use nearest
  sampling and prevent neighboring sprites bleeding into each other.

## Work and acceptance

1. Establish the representative scene with coarse Keiana, one enemy, paving,
   architecture, Spirit Wings, a melee effect and the principal HUD artwork.
2. Complete environment/sanctuary, all playable characters/enemies/summons,
   all divine/combat effects, portraits/icons and menu artwork.
3. Import in a coordinated pass; inventory every production raster/material and
   document coverage, including unused historical assets separately.
4. Validate runtime assets, animation grounding and clipping, gameplay geometry,
   saved profiles, normal/enlarged UI and production combat readability.
5. Open the normal playable game in view. Record actual results and any remaining
   work below; do not call staged or unreviewed artwork complete.

## Implemented production coverage

| Track | Imported coverage |
| --- | --- |
| Environment | 14 textures: sanctuary/level ground, architecture, stations, nature, motion and legacy fallbacks |
| Characters | 17 motion atlases, 432 poses and 29 animation profiles, plus CombatPortraits |
| Interface | 31 textures: HUD, menu frames, talent trees, powers, portraits, equipment and relic icons |
| Effects | 13 atlases, 320 frames: all nine schools, Spirit Wings, combat accents, Wayfarer and Earthsplitter |
| Experience | One shared small crystal shape; existing tier tint and pickup dimensions retained |

All 77 production textures use prepared `ArtSource/PixelOverhaul` sources,
nearest filtering and no smoothing mipmaps. Six unused/historical textures
remain preserved separately. `Scripts/validate_pixel_overhaul.py` audits every
production texture and animation profile. Environment/MaterialCoverage.json
also records eight live analytic materials: seven re-authored here and the
already pixelated hostile cast warning retained unchanged.

Ground and overlay brightness is 0.70 to keep characters and warnings readable.
Water, interaction halos, golden light and contact shadows use deliberate pixel
steps. Measured padded character sheets preserve the original source-to-world
scale, foot anchors, frame indices, clip clocks and attack release timing.

Portraits center the character's face; Keiana remains a natural quadruped with
a straight sword held by its handle. Alpha holes and atlas gutters were reviewed
against light and dark backgrounds. Existing text, item/power IDs, save format,
combat rules, camera and collision are preserved. The UI also shares complete
blessing-card bounds between drawing/hover/hitboxes and fits long talent-title
words before wrapping at enlarged text settings.

## Validation record

- Editor compile: `Saved/Logs/Build-Pixel-03.log`, succeeded.
- Native gameplay suite: `Saved/Validation/Pixel-Native-02/index.json`,
  93 succeeded, zero failures or warnings.
- Production asset audit: `Saved/Validation/PixelOverhaul/AssetCoverage.json`,
  1,443 passed, zero failures; 77 textures, 29 profiles and eight materials.
- Environment: `Saved/Validation/Environment/Pixel-Final-01/Report.json`,
  253 passed, zero failures. Reviewed sanctuary, foliage, arch clearance,
  crowded combat, river crossing, and timer/XP/objective bars at 1600x900.
- Pan: `Saved/Validation/Pan/Pixel-Final-01/Report.json`, 288 passed, zero
  failures at 135% interface text. Reviewed all four portraits, Spirit Wings,
  mixed summons, Stone Ward, vines and enlarged melee effects.
- Sanctuary: `Saved/Validation/Sanctuary/Pixel-Final-01/Report.json`, 201
  passed, zero failures. Includes purchases/refunds, permanent run capacities,
  blessing controls and actual cast fills at 0/25/50/75/100 percent.
- Source checks include UI 283/0 and effects 736/0; detailed results, raw
  generations, prompts, masks, measured layouts and hashes live in each track.
- Enlarged menus/effect gallery: `Saved/Validation/Refinement/Pixel-Final-02/Report.json`,
  350 passed, zero failures at 135% text and 1600x900. Reviewed talent titles,
  blessing focus/whole-card click areas, equipment, forge flow, portraits and
  divine effects. Includes a crowded combat fixture and save/settings checks.
- Normal playable game launched in the sanctuary with the real profile and
  brought to the foreground; the visible window was inspected. Launch log:
  `Saved/Logs/Pixel-Playable.log`. No audit flags are active in that session.
- The first refinement run exposed obsolete fixture positions/interaction
  setup; these were updated to the live card bounds, Archive prop and TO FORGE
  flow without changing gameplay. Earlier native assertions tied to old atlas
  coordinates now verify actual source scale and complete wide-pose extent.

Rendered audits use explicitly synthetic fixtures and protect the player's
save/settings bytes. They validate actual game APIs and rendering, but are not
a claim of a complete human playthrough or exact seeded replay.

## Reproducible import and preservation

`Scripts/import_pixel_overhaul.py` imports all prepared tracks in sequence.
`-RoguePixelVerify` runs the read-only coverage audit afterward. For a bounded
follow-up, `-RoguePixelTracks=environment_materials,ui` selects those importers;
`-RoguePixelCast=SpiritBeast` limits a cast import to one measured sheet.
Read each track's README and manifest before changing prepared imagery.

Original production assets were copied to
`Saved/PixelOverhaulBackup/Content/Art` before replacement. Original ArtSource
files and raw generations are retained; review sheets are never imported as
production textures. The current scene is not driven by a full-screen filter.
