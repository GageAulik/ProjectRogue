# Pixel UI inventory

The UI track re-authors 31 production and compatibility textures. All names
below are source filenames under `ArtSource`; production stable
IDs, effects, language and UI input behavior remain unchanged.

## Live art families

| Family | Files | Layout constraints |
| --- | --- | --- |
| UI | StonePanel, BlessingCard, Button, Ornaments | Panel/button nine-slice rails; measured transparent button padding; Ornaments is 4x4 with cropped horizontal wreath. |
| UI | PowerIcons | 8x8 stable power/school icon ordering; `power-icon-map.json` is identity reference, not current wording. |
| UI | TalentHoplite, TalentHecate, TalentAtalanta | 8x8, 60 active cells per character; preserve `TalentArtPlan.json` IDs/order. Locked state uses separate desaturation materials. |
| UI | TreeHoplite, TreeHecate, TreeAtalanta | Crop-to-fit backgrounds used behind trees and combat portraits. |
| Wayfarer | TalentWolf, TreeWolf | 8x8 talent sheet and crop-to-fit background. Four active wolf talent icons use Pan cells instead. |
| Pan | PanIcons | 4x4; school, eight powers, and four wolf talent aliases. Locked material also samples this atlas. |
| Wayfarer | WayfarerSymbols | Irregular 1536x1024 sheet: health/dodge/portrait frame, minimap, timer, four fills, six pickup/minimap symbols. Measured well contours and source rectangles must match. Nuke world pickup shares the first symbol. |
| ChronicleUI | ChronicleMeters | Irregular 1536x1024 sheet; live XP/objective/timer fill fragments sampled in Wayfarer HUD. Legacy meter fallback remains loaded. |
| ClassicUI | BlessingNeutral, BlessingHover, BlessingHeader | Dark card wells; text remains separately rendered. Neutral/hover share exactly the same source pixels and use native state tint. Header uses measured crop. |
| Refinement | RefinementUI | Measured talent node frame strips. Contains legacy baked deity wordmarks, but `DeityName` has no callers. |
| Refinement | EquipmentVariants | 4x4, 16 stable equipment base item icons. Shared with world equipment. |
| GearUI | EquipmentExpansion, EquipmentInterface | 16 + 10 measured square regions; NOT uniform 4x4 grids. Preserve `regions.json` and `RogueEquipmentArtRegions.h` mapping. |
| TalentUI | TalentConnections | Measured arrowhead and socket rectangles; paths are drawn separately by canvas. |
| Ascendant | Earthsplitter, PackwardensBond | Two whole transparent named-item icons, shared with world equipment. |
| Root | RogueRelics | Six stable named weapon icons in 3x2 sheet; shared with world equipment. |

## Ownership coordination

- Cast track owns `Pan/CombatPortraits`; UI owns `UI/CharacterPortraits` fallback.
- `Wayfarer/WolfRelics` contains a portrait and three sword icons; it is included
  in this track, with a separate gear packing helper from the cast agent.
- `RogueExpansion` fallback icon atlas is also used by world sprites. It is
  included here; environment agent supplied its independent packing helper.
- `Refinement/GodCards` is loaded but has no rendering caller. It was re-authored
  for compatibility, separately identified from visible production art.
- Fonts are live text, not raster artwork to pixelate. Retain legibility and
  existing measured text overflow handling at ordinary and enlarged UI scale.

## Proposed visual scale

Use approximately 24-32 logical-pixel subjects for inventory, talent and power
icons, with deliberately clustered shading and no fine photographic grain.
Maintain recognizable subject distinctions. Use 2-3 displayed pixel clusters in
ordinary 1440x900 interface art, with simple stepped metal corners. Never perform
full-screen pixelation or rasterize text. Confirm the shared art specification
under the shared `Docs/PixelArtOverhaul.md` specification.

## Integration and verification

Use a separate generated source folder with full prompts, hashes, original
sources and measured regions. Keep nearest sampling/no mipmaps for UI artwork;
the old `Tree*` importer explicitly uses bilinear filtering and must be updated
for the new art. Check vitals at empty/partial/full, timer background, objective
and XP fills, minimap, blessing cards, talent trees and locked state, inventory,
forge, difficulty and nested keyword tooltips at normal/enlarged interface scale.
