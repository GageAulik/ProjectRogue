# Pixel environment and legacy world track

Staged production artwork for the approved coarse Keiana style, authored with the
built-in image tool. Full generation prompts and raw outputs are preserved here;
the historical illustrated source family remains unchanged. Runtime import and
rendered acceptance are coordinated by the root task.

`Prepared/` contains fourteen PNGs consumed by
`Scripts/import_pixel_environment.py` under the existing production asset names:

- Architecture: sixteen original prop identities, including arch, pillars,
  monument, tomb, pottery, stairs, statue, wall, brazier and small offerings.
- Nature: sixteen original tree, root, rock, brush, bank, reed and canopy identities.
- Stations: eight original portal, armory, shrine, forge, archive, offering table,
  treasure chest and oath altar identities.
- Paving, Court, Earth, Path and Riverbed: five opaque128×128logical pixel tiles.
- ObliqueArch: large approved diagonal arch,128logical pixels across, retained
  original canvas and two-pier foot convention.
- BlessingAltar:64logical-pixel design fitted into the exact existing measured UV
  region, retaining gray stone, bronze bowl and upgrade symbols.
- EnvironmentMotion: all32frames,8each for orange/cyan/purple fire and blue portal,
  fitted to the exact previous measured extents and shared base anchors.
- LegacyWorld: complete RogueAtlas16-cell sheet and Minotaur/Oracle singleton
  fallbacks. These preserve existing atlas positions and old visible footprints.

World geometry, actor scale, sprite UV tables, collision, stable identities,
procedural placement and approved camera remain unchanged. Generated artwork is
isolated, uniformly fitted and snapped to a deliberate logical grid, with a palette
that preserves small distinct accent colors. Production textures use nearest
sampling, no mipmaps, true binary alpha and clear transparent RGB. The floor tiles
remain unprojected top-down material textures; world XY rendering supplies the
approved50degree view.

The companion material script reauthors existing ground/water/overlay sampling,
site halo, golden descent and golden ground seal. World UV scale remains1/384;
ground sampling uses3world-unit cells, the golden beam approximately4world-unit
cells and the seal3.25. The eight-second golden loop, depth testing, Tint and
existing shader parameters remain intact. Hostile attack telegraphs belong to the
separate combat-effect track.

The old projectile/pickup symbols Orb, Spear, Arrow, Stone, Heart, Magnet, Rune and
rarity marks are already native32×32nearest-sampled code-generated shapes in
`URogueSpriteComponent::MakeGlyph`. They do not use detailed fallback raster art.
Equipment icons, the Odyn symbol and experience crystal imports are owned by the
UI/effect tracks.

## Source validation

`Scripts/check_pixel_environment.py`:122checks passed,0failed. Verified historical
source hashes, all14prepared image hashes, genuine crisp alpha/empty transparent
RGB,40nonempty environment regions, five20-color-or-less terrain tiles and32
motion frames with eight distinct frames in each row. `Validation.json` records
the exact checks. This is source validation; it does not claim rendered in-game
projection or transparency acceptance.

Reproduction uses the bundled Python3.12runtime and project `.tools/art`
dependencies. Run `prepare_pixel_environment.py`, then
`prepare_pixel_legacy_world.py`, then `check_pixel_environment.py`. Import only in a
coordinated editor session after the original Content/Art has been backed up.
