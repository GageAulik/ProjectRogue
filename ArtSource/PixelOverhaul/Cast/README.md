# Cast pixel overhaul

Staged original re-authoring follows `Docs/PixelArtOverhaul.md` and the approved
coarse Keiana reference. Production assets are not replaced by the presence of
these files. Import and runtime review are coordinated by the main task.

Coverage: 17 animation textures, 432 poses, 25 logical character profiles, and
the four-character `CombatPortraits` texture. Original source atlases, animation
clips, frame order, release times, IDs and gameplay remain preserved.

The UI track owns portrait presentation, `CharacterPortraits`, and the mixed
`WolfRelics` sheet; this track owns `CombatPortraits` artwork only.

Generation uses the built-in image tool. Raw generations and full prompts are
retained; authorized local cleanup and packing keep transparent padded cells
and measured foot anchors. The import script must preserve existing clip maps.

Final cast sources: all 17 motion sheets / 432 frames and four main portraits
are prepared. `Coverage.json` records source hashes, complete alpha assignment,
valid foot anchors, zero neighboring poses admitted, and preserved world-pixel
scale. All 25 motion contact pages and both portrait consumers were inspected
against dark and light backgrounds. The boar death row was repaired with a
separate imagegen edit; original generation and repair prompt remain retained.

Motion sheets use doubled canvas dimensions and doubled profile scale grids.
The quotient Columns/TextureWidth and Rows/TextureHeight is invariant, preserving
world size per source pixel. Original clip frames, FPS, release frame and loops
are preserved. `import_pixel_cast.py` updates the established profiles and the
Hoplite/Hecate/Atalanta aliases. The Wolf aliases preserve native hero clips.

The cast agent additionally prepared four UI gear sheets (WolfRelics,
EquipmentExpansion, EquipmentInterface and EquipmentVariants) with
`prepare_pixel_ui_gear.py`. These use whole connected objects packed into the
existing UI consumer regions; ring/bow/necklace holes have explicit matte seeds.
The UI track owns their import manifest and production integration.
