# Original pixel artwork

Created with the built-in Image Generation tool for Project Rogue. Original raster sources remain here and are imported as native Unreal textures. Runtime UV selection and frame metadata select artwork from whole images; the animation measurement workflow does not split, crop, resize, key out backgrounds or otherwise rewrite the PNGs.

The initial atlas and ground images are each **1254 × 1254 pixels**. The original atlas retains four-by-four fallback sampling. Other sheets use their own measured rectangles or documented layout; a grid requested in an image-generation prompt is not proof that every returned silhouette fits that grid.

- `RogueAtlas.png`: hero, five enemies/boss, Greek architectural props, experience crystal and equipment chest. Imported as `/Game/Art/T_RogueAtlas`.
- `StyxGround.png`: repeating low-contrast basalt floor. Imported as `/Game/Art/T_StyxGround`.

The original atlas remains available for scenery and fallback sprites. Combat characters now use actual frame animation: six weapon-specific hero sheets for the Fallen Hoplite and Hecate, plus six paired enemy sheets. See [animation sources and sampling](Animations/README.md), the [original animation prompts](Animations/prompts.json), and the [Hecate prompts](Animations/hecate-prompts.json). These are right-facing three-quarter poses mirrored in play, not a complete eight-direction animation set.

## Expansion artwork and provenance

| Source file | Generated source identifier | Imported Unreal texture |
| --- | --- | --- |
| `RogueExpansion.png` | `exec-ca32aba3-2c21-48d4-bfb4-7d4691141f47.png` | `/Game/Art/T_RogueExpansion` |
| `RogueMinotaur.png` | `exec-92c04613-6c77-4f34-a991-bce6b2def5b4.png` | `/Game/Art/T_RogueMinotaur` |
| `RogueOracle.png` | `exec-434c2300-34d4-48cd-a76b-a9b6f3185fba.png` | `/Game/Art/T_RogueOracle` |

The expansion source was arranged in this four-by-four order. The table identifies the artwork; it is **not an instruction to sample equal cells**:

| Row | Column 1 | Column 2 | Column 3 | Column 4 |
| ---: | --- | --- | --- | --- |
| 1 | Harpy | Archer | Gorgon | Hound |
| 2 | Minotaur | Oracle | Gate | Shrine |
| 3 | Armory | SpearIcon | BowIcon | StaffIcon |
| 4 | ArmorIcon | BootsIcon | AmuletIcon | Laurel |

The dedicated Minotaur and Oracle images are retained RGBA static replacements/fallbacks, sampled from the full texture. Their current animated characters use `Animations/MinotaurOracle.png`. The expansion source's other props and icons use measured pixel rectangles in `URogueSpriteComponent::GetAtlasUV`, normalized by the actual 1254-pixel dimensions. This avoids sampling neighboring art where generated silhouettes cross a nominal cell edge.

## Animation and named weapon sources

| Source group | Files | Sampling |
| --- | --- | --- |
| Fallen Hoplite | `Animations/HeroSpear.png`, `HeroBow.png`, `HeroStaff.png` | Measured frame rectangles and foot anchors; 20 poses per sheet |
| Hecate | `Animations/HecateSpear.png`, `HecateBow.png`, `HecateStaff.png` | Measured frame rectangles and foot anchors; 20 poses including blink per sheet |
| Twelve enemies | `ShadeShield.png`, `SpiritBeast.png`, `EliteBoss.png`, `HarpyArcher.png`, `GorgonHound.png`, `MinotaurOracle.png`, all under `Animations/` | Two characters per sheet; 16 poses each |
| Six named weapons | `RogueRelics.png` | Verified three-by-two icon layout; 1536 × 1024 source |

All twelve animation PNG headers identify RGBA sources. Hero/Hecate sheets are **1122 × 1402** and paired-enemy sheets **887 × 1774**. The nominal four-column clip layout determines pose order, while [frame-measurements.json](Animations/frame-measurements.json) supplies each pose's actual rectangle, anchor and convex alpha envelope. A 16-plane material mask excludes neighboring pose fragments admitted by an expanded rectangle. This metadata is separate from the original pixels. Per-pose visual review remains necessary; metadata alone does not prove every effect is intact.

The relic source contains Styx Thorn, Moonstring and Ember of Hecate in its top row, then Aegis of Dawn, Artemis' Last Light and Hecate's Judgment in its bottom row. [RelicsPrompt.md](RelicsPrompt.md) preserves the exact generation prompt and alpha-inspection notes. `RogueItemArt.h` shares the six named UV identities between inventory icons and world pickups; the original sheet is imported as `/Game/Art/T_RogueRelics`.

## Import and rendering

`Scripts/build_art_assets.py` imports the original atlas, ground and static expansion assets, configuring nearest filtering, no mipmaps, sRGB and no texture streaming. Sprite textures use clamped addressing and the unlit masked `M_RogueSprite`; ground uses wrapped addressing. Existing imported assets are preserved by the setup script, so replacing a source PNG requires an explicit editor reimport.

For animation sources, [analyze_animation_layouts.py](../Scripts/analyze_animation_layouts.py) reads alpha and writes `frame-measurements.json` plus native `RogueAnimationFrames.inl` metadata without altering the PNGs. [build_animation_assets.py](../Scripts/build_animation_assets.py), run through Unreal's Python commandlet after compiling the editor, imports the twelve whole textures and updates eighteen standard `DA_*` animation profiles with measured layouts and clip definitions. It also maintains the masked, unlit `M_RogueAnimated` material. Profile IDs can be overridden by separately configured assets. Existing texture assets are reused, so changed source images still require reimport.

[build_relic_art.py](../Scripts/build_relic_art.py) imports/reimports the whole relic sheet with nearest filtering, uncompressed color data, no mipmaps and clamped addressing. The source and maintained import scripts are recorded here; current build/import execution and rendered verification belong in [the verification record](../Docs/Validation.md).

`M_RogueWorldGround` samples `T_StyxGround` from world XY coordinates divided by 384. Textured floors and paths share the same pixel scale and texture phase. A 1,536-unit chunk spans four repeats, so integral-chunk world rebasing preserves the repeating pattern. `M_RogueGround` remains available for conventional mesh UVs; `M_RogueFlat` supplies solid-color accents.

Small projectile, pickup and effect glyphs are generated by native code. The procedural score and sound cues are synthesized separately from the raster sources recorded here.

## Atlas generation prompt

Create ONE production game sprite atlas for an original dark Greek mythology pixel-art roguelite called ProjectRogue. Use case stylized-concept, asset type transparent gameplay sprite atlas. Square 1024x1024 image, EXACT 4 columns by 4 rows, each cell 256x256, transparent background everywhere outside the sprites. No words, labels, numbers, grid lines, panels, scenery background, or watermark. Each object fully contained in its own cell with at least 24 pixels transparent margin; center horizontally, feet/base aligned about 224px down its cell. Render sprites as meticulously hand-placed 32x32 or 48x48 pixel art enlarged with perfectly sharp square pixels, no soft edges, no antialiasing, no painterly brushstrokes. Consistent top-down oblique 3/4 RPG viewpoint, dark atmospheric retro PC dungeon crawler aesthetic, rich readable silhouettes with 5-8 shades per material, charcoal outlines, weathered bronze, ivory bone, desaturated moss, spectral teal. Same light direction upper left. Character figures face slightly toward lower right. Exact cell order: row1: (1) fallen Greek hoplite hero, bronze Corinthian helmet with small crimson crest, bronze cuirass, dark red cape, small round shield, spectral teal spear held close; (2) hooded pursuing shade, torn charcoal robes, bright teal face and wispy feet; (3) skeletal Greek warrior, round battered bronze shield and bone sword; (4) floating ranged spirit, purple ragged robes with lavender glowing hands and no weapon. Row2: (1) charging underworld beast, crouched dark gray boar with bone tusks and amber eyes; (2) elite bronze-armored revenant with red crest and larger shield; (3) imposing Underworld warden boss with tall horned bronze funeral mask, long black gold-trimmed robes and teal polearm, fills more of own cell; (4) upright weathered marble Doric column, cracked shaft moss at base. Row3: (1) broken marble column stump with rubble at base; (2) low ancient Greek burial sarcophagus with carved lid; (3) bronze tripod brazier with vivid cyan flame; (4) sparse dead shrub and asphodel flowers. Row4: (1) ruined Greek gateway of two short pillars and cracked lintel, complete silhouette; (2) cluster of dark stone boulders with tiny moss; (3) small bright cyan diamond experience crystal, centered near cell center rather than floor; (4) small golden equipment reliquary chest with ivory highlight, centered near cell center. This atlas will be sampled directly at exact cell UV coordinates; absolutely preserve a regular 4x4 grid and true alpha transparency. Original designs, no copyrighted characters.

## Ground generation prompt

Create a single seamless square ground tile texture asset for an original Greek Underworld dark pixel-art RPG. 1024x1024, opaque. Orthographic directly overhead flat material texture only, absolutely no horizon or perspective or shadows from unseen objects. Hand-placed crisp square pixel art, underlying logical resolution128x128 enlarged 8x with nearest neighbor, limited dark desaturated stone and muted brown palette. A naturally irregular field of small ancient cracked basalt flagstones, flat worn edges, very sparse ochre dirt between stones, occasional tiny dull moss and chips. Low contrast so bright small character sprites and enemy warning shapes read clearly on top. Palette mainly near charcoal olive-gray #242c2c, #2e3835, #38403a, subtle edge highlights #505344 and dark seams #171f20. Do not include columns, walls, props, bones, vegetation clumps, runes, glowing lights, or any large focal point. Tileable on all four edges; no framed border, text, watermark, or gradients. This is a repeating walkable arena ground texture, not concept art.
