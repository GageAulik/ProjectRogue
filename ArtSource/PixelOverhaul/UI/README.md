# Coarse pixel UI artwork

This track replaces 31 production and compatibility texture assets under the
shared `Docs/PixelArtOverhaul.md` direction. `ImportManifest.json` is the exact
import contract: stable asset paths, source dimensions, original sources,
generated raw files, prompts, hashes and cleanup provenance are recorded there.

The replacement includes the health/dodge/portrait frame, minimap, timer,
XP/objective meters, all menu/button/blessing/talent frame families, all four
talent icon sheets and backgrounds, power/Pan icons, gear and named relics,
fallback character portraits and the mixed expansion fallback atlas. GodCards
has no active rendering caller but is included because the game still loads it.
The main CombatPortraits sheet belongs to the cast track.

All raster artwork was re-authored with the built-in image generator. Raw outputs
and their complete prompts remain next to prepared images. Old ArtSource files
are preserved. Python removes generated matte, fills transparent RGB from nearby
paint, darkens exterior pale matte seams, and packs subjects into the established
atlas footprints. Silver, stone, linen and other light details inside subjects
are retained. Dark/light review PNGs are proof images, never production imports.

`Scripts/prepare_pixel_ui.py` owns the manifest and common UI cleanup. The separate
`prepare_pixel_ui_gear.py` and `prepare_pixel_expansion.py` helpers own measured
gear/fallback packing. Re-run those helpers before the common preparation script
when changing their raw files. `Scripts/import_pixel_ui.py` preserves stable
asset paths and applies nearest sampling, no mipmaps, clamp addressing and RGBA
compression. Root integration serializes Unreal imports.

Live fonts, language, stats, layout, inputs and stable IDs are preserved. Small
presentation changes accompany the new textures: blessing focus uses a
warm bright tint on exactly the same pixels as the neutral card; the unused
DeityName helper now renders the existing school name as live text instead of
sampling a baked wordmark. Long talent titles fit their longest complete word
before wrapping, so Counterthrust remains whole at enlarged text settings.
Card rendering, hover, native hitboxes and the full-envelope validation share
one bounds helper; the audit no longer samples coordinates from the old layout
before the action sidebar. No balancing changes are part of this track.

`Validation.json` records 283 passing source-level provenance, canvas/alpha,
atlas gutter, empty-well and focus-geometry checks, with zero failures across
the complete 31-texture manifest. `UI-Contact-Review.png` shows the visual
families together. These checks supplement the root's native and rendered game
audits; they do not imply those separate runtime checks have completed.
