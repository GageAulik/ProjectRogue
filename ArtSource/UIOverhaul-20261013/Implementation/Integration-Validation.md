# UI overhaul: integration and validation contract

**Current status — 2026-10-13: runtime integrated and validated within the documented scope.** The user authorized implementation. All five assets are imported with provenance in `Saved/Validation/UIOverhaul-20261013/AssetImport.json`; the runtime theme and consumers are integrated. The final Editor build succeeded (`Build-Final-Succeeded.log`). `Native02/Report/index.json` records 37 passing tests: 35 clean passes and two passes with warnings from transient fixtures without authored props; zero failures. Rendered suites passed 3,906 checks with zero failures and produced 219 production PNGs across five unified-menu runs, three Settings runs and a fresh-launch run. All 181 protected files and five source hashes remained unchanged.

The final build/native paths above are under `Saved/Validation/UIOverhaul-20261013/`. Its `Summary.json` links the actual reports and `VisualReview-Initial.md`, `VisualReview-Final.md` and `Settings-VisualReview.md`. `Docs/UIOverhaul-20261013.md` consolidates results and limits. Exact documented samples were visually inspected, not all 219 PNGs. Initial spacing defects were fixed and rechecked in fresh captures. Bounded automated and visual validation is complete; separate final user acceptance, exhaustive viewport/string coverage, human-controller hardware testing, gameplay/balance certification and a rebuilt packaged release are not claimed.

## Original plan and acceptance contract (historical)

The original preparation plan is preserved below with current shared-path corrections. Future-tense instructions and proposed checks in this historical section are not outstanding work or claims of completed coverage; the current status and final reports above define what actually ran. In particular, the original proposal to assign a universal set of per-component native grids was not adopted: no documented universal border/banner grid exists, while the 32×32 equipment/power glyph contract remains enforced. Paths are relative to `B:/Rogue/ProjectRogue` unless they start with `/Game` or a drive letter.

## Approved direction and boundaries

Use `ArtSource/UIOverhaul-20261013/Review/Campfire-Concept-v8-Subtle-Styx.png` for the selected outer-frame treatment. Preserve its original beast-head finials, charcoal cloth, lanterns, right-side sword, sculptural curls, restrained gold glints, and small Greek details. Do not reintroduce the heavier vines or altered pixel treatment from v5–v7. Use `Review/Banners-Borders-Rarity-v4.png` for the common crimson banner family, rarity rims, neutral trait diamonds, and integrated focus treatment; v8 overrides its outer-body border details only.

Frozen reference SHA-256 values:

| Reference | SHA-256 |
| --- | --- |
| Campfire v8 | `5bb9a77290fd4662c5141f1c1c317ab47fc72dbcb80a38f3bc74fc1f53ef66bf` |
| Banner/rarity/focus v4 | `d89e6a98ed55bf62e61edafbbc3eb8823e64294397534f22cece68531a9d4690` |

The current request updates matching menu banners to the selected Equipment-family treatment. Earlier instructions protecting the old menu banner do not prohibit that approved replacement. The existing power-selection card frames remain protected. Mockup names, values, characters, and icons are illustrative; existing live data, approved sprites, and authoritative descriptions take precedence.

Keep the approved `/Game/Art/Characters20261012/DA_Atalanta`, `DA_Hecate`, `DA_Hoplite`, and `DA_Keiana` profiles and their textures unchanged. Preserve all 96 poses, anchors, masks, sampling, gameplay timing, character display names, and save identities: `FallenHoplite` and `StyxWolf`. Do not change the camera or world art. Campfire sprites retain their approved native-pixel scale independently of weapon width.

## Existing consumers and integration seams

| Exact source file | Current responsibility | Integration requirement |
| --- | --- | --- |
| `Source/ProjectRogue/RogueUIArt.cpp` | `LoadUIArt`, `ArtRegion`, `Art`, `ArtFrame`, `PixelIconFrame`, `TalentFrame`, diamond icons | Load the new versioned textures. Keep existing icon/character loaders. Audit direct `PixelIconFrame` and legacy `ArtFrame` users so old ornament does not remain underneath the new frame. |
| `Source/ProjectRogue/RogueSelectionCanvas.cpp` | `SelectionFrame`, `SelectionBannerArt`, `MenuHeading`, `SelectionDiamondFrame`, cursor feedback | Introduce explicit frame roles. Preserve power-card art before dispatching ordinary panels, buttons, equipment slots, and neutral traits to new roles. Replace old banner crop/text coordinates with measured metadata. |
| `Source/ProjectRogue/RogueSelectionStyle.h` | Palette and actionable-hit filtering | Keep disabled/read-only/modal/scroll-block semantics. Rarity focus must retain its rarity hue; neutral action focus uses the approved warm integrated rim. |
| `Source/ProjectRogue/RogueHUD.h` | Shared helper signatures and `UIArt` map | Declare any role/metadata contract once rather than screen-specific variants. |
| `Source/ProjectRogue/RogueHUD.cpp` | Shared `Panel` and `Button`; preparation shell, boon cards, pause | Maintain identical draw/hitbox coordinates. `Button` must continue rejecting disabled actions. Protect boon-card silhouettes while replacing ordinary shell routes. |
| `Source/ProjectRogue/RogueSanctuaryCanvas.cpp` | Campfire roster, preview, selection, identity, traits | Use the new outer frame/banner and neutral trait diamonds. Keep live character/fire animation, preview-versus-commit behavior, pending Forge protection, and future roster pagination. |
| `Source/ProjectRogue/RogueInventoryCanvas.cpp`, `RogueGearLayout.h`, `RogueGearTooltip.cpp` | Equipment, inventory, comparisons, drag targets, authoritative descriptions | Equipment slots use neutral shells plus rarity rims and separate equipped badges. Layout and hit regions move together. Keep shared affix descriptions and full scrollable comparisons. |
| `Source/ProjectRogue/RogueDealerCanvas.cpp`, `RogueDealerLayout.h` | Dealer stock, purchase, comparison, refresh | Keep costs, ring target, stock persistence, purchase/refresh atomicity, and tooltip/action separation. |
| `Source/ProjectRogue/RogueForgeCanvas.cpp`, `RogueSalvageCanvas.cpp` | Forge outcomes and paid choice; salvage selection/confirmation | Preserve pending choice and all confirmation/protection rules. Reduce nested decoration without removing necessary transaction context. |
| `Source/ProjectRogue/RogueOptionsCanvas.cpp` | Nine Settings categories | Preserve all controls, descriptions, persistence, binding capture, and display confirmation. This uses a 1920×1080 reference canvas; do not apply legacy 1440×900 HUD coordinates directly. |
| `Source/ProjectRogue/RogueMainMenuHUD.cpp`, `RogueTelemetryHUD.cpp` | Title and consent/playtest UI | Preserve animated background and current title behavior. Consent retains equally available accept/decline paths and remembered choice. |
| `Source/ProjectRogue/RogueRunOverview.cpp`, `RogueResults.cpp` | In-run build inspection and Results | Preserve tabs, pagination, read-only behavior, reward/save state, and long descriptions. |
| `Source/ProjectRogue/RogueTalentCanvas.cpp`, `RogueQuestCanvas.cpp`, `RogueDestinationCanvas.cpp`, `RogueCrossroadsCanvas.cpp`, `RogueSanctuaryUpgradeCanvas.cpp` | Talents, quests, destination/difficulty/blessings and upgrades | Apply the common hierarchy and appropriate frame role while retaining every unlocked/locked/selected state, cost, and control. |
| `Source/ProjectRogue/RogueShrineCanvas.cpp`, `RoguePowerScrollHUD.cpp`, `RoguePowerAscensionHUD.cpp`, `RogueWayfarerHUD.cpp`, `RogueWardenHUD.cpp`, `RogueScarcityArtCanvas.cpp` | World-site and special choice overlays | Inspect direct frame draws as well as shared helpers. Keep approved power-card artwork wherever it is the actual protected selection surface. |

The main risk is the current `SelectionFrame` shape heuristic: a tall `4/7` panel uses the full protected power card, square cells use the old icon/talent stack, and other panels borrow corner/rail crops from `BlessingNeutral`. An ordinary-panel change must not accidentally restyle a power card or leave two frame layers. Prefer explicit roles at the call site with a compatibility fallback during migration, then verify every legacy call.

Existing runtime asset paths that must remain distinguishable:

| Asset family | Existing path |
| --- | --- |
| Protected power card art | `/Game/Art/ClassicUI/T_BlessingNeutral`, `T_BlessingHover`, `T_BlessingHeader` |
| Current menu banner | `/Game/Art/UIPolish/T_MenuBanner` |
| Legacy generic UI | `/Game/Art/UI/T_UIStonePanel`, `T_UIButton`, `T_UIOrnaments` |
| Gear atlas art | `/Game/Art/GearUI/T_EquipmentInterface`, `T_EquipmentExpansion` |

Imported destinations: `/Game/Art/UIOverhaul20261013/T_PanelFrame`, `T_MenuBanner`, `T_ButtonFrame`, `T_TraitDiamond`, and `T_EquipmentSlot`. Additional masks or size variants belong in the same versioned directory. Existing power cards, icons, character atlases, materials, and unrelated packages were not part of this five-texture import.

## Source, sampling, and draw contract

`Implementation/Asset-Prompts.txt` defines the five component roles. Generated/extracted assets need independent visual and alpha review before import; a flat concept screenshot is not a runtime background. Text, values, characters, fire, rarity, and input state remain live layers.

For every approved component, freeze the PNG and record its SHA-256, dimensions, alpha bounds, native pixel density, content insets, text-safe rectangle, fixed ornaments, permitted stretch/tile regions, and intended draw sizes. State variants must have the same canvas and registration. Do not silently trim transparent margins differently between normal, focused, selected, or disabled states.

| Component | Recommended construction |
| --- | --- |
| Ornate outer body | Draw the complete silhouette with uniform scaling at approved aspect ratios. If different panel shapes require adaptation, split fixed corner/side ornaments and plain rails explicitly, or author separate variants. Never nine-slice through beast heads, cloth, lanterns, sword, or curls. Draw the quiet interior separately behind the frame. |
| Banner | Complete uniformly scaled silhouette; live title centered inside the measured text-safe area. Do not stretch laurels/swords/pennants or reuse the old `2172×724` banner's crop/text constants. |
| Button | Fixed endcaps/side diamonds with only a documented plain center strip stretched or tiled. A complete silhouette is acceptable at its approved aspect ratio. Focus is an integrated rim overlay, not external corner brackets. |
| Neutral trait | Complete diamond frame with an upright icon as a separate draw. Do not rotate the icon, add rarity, or substitute the protected boon-card diamond automatically. |
| Equipment slot | Complete square neutral shell; inset rarity rim, upright icon, separate equipped badge. Common gray, Magic blue, Rare gold, Unique orange, Legendary red remain recognizable in normal and focused states. |
| Plain small panels/tooltips | A measured nine-slice is appropriate only when the edges are plain and all fixed details sit in preserved corners. Reuse the same role/metadata rather than a bespoke visual on each screen. |

Match the established UI import contract: `TextureFilter.TF_NEAREST`, `TextureMipGenSettings.TMGS_NO_MIPMAPS`, `TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP`, `sRGB=True`, `never_stream=True`, and clamp address modes on both axes. Confirm these settings on saved assets, not just task options. Use unpremultiplied RGBA source alpha and the existing translucent UI draw path; inspect light/dark backgrounds for halos and painted checkerboards. Never use `-NullRHI` screenshots to approve sampling or alpha.

Snap adjacent slice destination edges to the same physical-pixel boundaries; sample source bounds consistently and keep sufficient transparent gutters in any atlas. Test a small and large draw for seams. Keep apparent art pixel density consistent across panel, banner, button, and diamond; a high-resolution extraction alone does not establish its intended runtime scale. Do not apply character body scaling rules to unrelated UI assets.

Existing importers `Scripts/import_ui_polish_banner.py`, `import_classic_ui.py`, and `import_pixel_ui.py` are useful implementation examples, not overhaul commands: they replace existing packages and can overwrite protected art. A dedicated manifest-driven importer should validate source hashes, require exact allowlisted destinations, report imported properties, and refuse missing/changed input. Its command is intentionally not specified as runnable until that script and manifest exist.

### Pixel compliance audit — 2026-10-13

The user's follow-up requires the new kit to follow the established pixel standards. The five files in `Implementation/Assets` are preserved sources now imported into the runtime. At preparation time visual compliance required engine review; that bounded review is now complete and linked above. PNG dimensions, generation prompts, RGBA mode or nearest-filter import alone do not establish compliance. No universal border/banner native sampling grid is asserted for this kit.

#### Verified rules and their scope

| Rule or number | Authoritative evidence | What it actually governs |
| --- | --- | --- |
| **32×32 effective samples per equipment/power icon** | `Docs/ArtDirection.md:1187–1193`; `Scripts/import_power_icon_sampling.py` quantizes UVs to `(min(floor(saturate(UV)*32),31)+.5)/32`; `/Game/Art/Mastery/M_UIIconPixel32` is loaded in `RogueUIArt.cpp:23` | The image inside an item/power frame. This is not a 32×32 limit on its surrounding border, a banner, or an entire menu. High-resolution source may be archived, but runtime must enforce the icon budget. |
| **12% minimum clear display padding per side, normally 12–15%**; preserve aspect and use separately fitted square/diamond bounds | `Docs/ArtDirection.md:1197–1204` | Icon silhouette fitting. Do not spend the padding on a frame overlap or clip artwork to conceal an oversized fit. |
| Scarcity: **32×32**, centered fit **0.76**, source alpha **≤0.08 rejected** | `Docs/ArtDirection.md:1217–1227`; `Source/ProjectRogue/RogueScarcityItemArt.h`; `RogueUIArt.cpp:240–248` | Existing sixteen measured Scarcity icon regions. Do not apply their alpha cutoff universally to painted UI-frame shadows. |
| Host helms: shared **32px** icon sampler and **0.82** square fit; Mastery diamond fits are measured per glyph | `RogueUIArt.cpp:249–255`; `Scripts/import_power_icon_sampling.py` `diamond_fits` | Existing icon presentation choices. Preserve them unless a separate measured fit correction is needed; do not replace every glyph fit with one assumed percentage. |
| Spring **64×64**; Ascension background **480×300** at **1440×900**; specific matching emblems **64×64** | `Docs/ArtDirection.md:1230–1237`, `1372–1377` | Explicit exceptions/assets with their own native budgets. None establishes a universal 64px frame or 480×300 whole-UI grid. |
| UI frames/icons use deliberate coarse shapes; square clusters, stepped contours, broad shadow/light areas, restrained palette; live text stays legible | `Docs/PixelArtOverhaul.md:17–31`; `Docs/ArtDirection.md:1405–1425` | The common visual rule. The older document's approximate 12–20 colors per character/object is not a verified universal UI palette cap. Avoid smooth painted microtexture or antialiased curves being mistaken for coarse pixel art. |
| Nearest, no mipmaps, real alpha and consistent effective pixel size across related assets | `Docs/ArtDirection.md:1205–1211`; `Scripts/import_pixel_ui.py:19–22`; `import_classic_ui.py:21–27`; `import_ui_polish_banner.py:27–32` | Required source/import/render treatment. Nearest removes interpolation; it does not reduce the detail budget or define an underlying grid. |
| Complete banner silhouette, nearest sampling, live title | `Docs/ArtDirection.md:124–131`; `RogueSelectionCanvas.cpp:85–110` | Banner composition/sampling rule. The existing PNG's **2172×724** dimensions and **2148×376** occupied crop are source coordinates, not an approved logical native resolution. |
| Humans roughly **40–43px**, Keiana roughly **33px**, **3 world units per logical pixel** | `Docs/ArtDirection.md:14–20` | The separately approved character revision only. World scale is not UI screen scale. The older roughly-32px character target is superseded for those characters and must not be applied to this kit. |

No reviewed document or importer establishes a numeric universal native grid for ordinary UI borders or banners. Do not label an arbitrary 32px, 64px, 480px, or three-screen-pixels-per-pixel target as an existing approved rule. Establish per-component native sampling and display scale from the approved coarse references at matched on-screen sizes, then record and validate it. PNG print DPI/PPI metadata is not the game's effective pixel density.

#### What the current renderer does — and does not prove

- `RogueUIArt.cpp:109–115` draws `ArtRegion` through `DrawTexture` with `UIScale`; it performs no logical-grid quantization. The banner, full protected cards, and ordinary rail samples currently use that path.
- `RogueSelectionCanvas.cpp:25–31` draws the protected **948×1659** card silhouette directly. Its source size is not a new native budget and this audit does not authorize altering the approved card.
- `RogueSelectionCanvas.cpp:47–67` uses **6 or 12 logical layout units** for ordinary rails, with separately sampled repeated strips. These numbers describe border geometry, not the resolution of the painted samples.
- `RogueUIArt.cpp:123–127` rounds procedural icon-frame facets to physical screen pixels and derives an edge of **3–6 layout units**. Screen snapping keeps edges crisp; it is not proof that the adjacent texture shares its pixel density.
- The main HUD uses a **1440×900 layout canvas** (`RogueHUD.cpp:185,200`), while Settings uses **1920×1080** (`RogueOptionsCanvas.cpp:83–86`). These are coordinate systems, not native texture grids. Fractional `UIScale` can give unequal screen coverage to neighboring source texels even with nearest filtering; inspect the actual target resolutions.
- The old UI staging script preserves/resizes to historical source dimensions and its validator checks hashes, alpha, gutters, and focus geometry. `prepare_pixel_ui.py:152–154` and `verify_pixel_ui.py:14–22` do **not** measure a coarse effective grid. A passing old source validator does not certify this kit's pixel density.
- Current integration closes the identified Power/Pan sampling gap: `SampledPowerAtlasIcon` uses one batched 32×32 texel-center draw with the existing diamond crop and centered padding. `PowerIcon`/`DiamondPowerIcon` retain Mastery's material sampler and no longer fall back to high-detail source art while it is pending. Scarcity retains its measured 32px route. Verify actual renderer output and readability across all consumers; these source changes alone do not establish visual acceptance or alter the protected full-card paintings.

#### Measured source-candidate evidence

Read-only Pillow inspection and visual inspection of all five files found RGBA sources with transparent interiors/exteriors as appropriate. The table uses alpha **>20/255** solely to distinguish visible bounds from faint residue; it does not prescribe a new production alpha cutoff. Bounds are `(left, top, right-exclusive, bottom-exclusive)` in source pixels. All five have **zero outer-canvas edge pixels above 20/255 and above 160/255**. Faint alpha residue reaches farther than the visible shapes; EquipmentSlot/TraitDiamond have alpha>0 residue at a canvas edge, so a nonzero-alpha bounding box alone should not be mistaken for clipped visible artwork. Most painted pixels have alpha 252–253, not 255; non-binary alpha alone is not evidence of a defect.

| Candidate observed | Source dimensions | Visible alpha bounds | SHA-256 prefix |
| --- | --- | --- | --- |
| `Assets/PanelFrame.png` | 1670×941 | (72,18,1597,922) | `a09c1bbc1c621fd0` |
| `Assets/MenuBanner.png` | 2172×724 | (22,161,2139,562) | `ae9e7c68f784b01e` |
| `Assets/ButtonFrame.png` | 2001×786 | (218,274,1783,505) | `3d4ed81cf06c0979` |
| `Assets/TraitDiamond.png` | 1254×1254 | (94,92,1160,1161) | `b229078b2b93b760` |
| `Assets/EquipmentSlot.png` | 1254×1254 | (114,116,1140,1137) | `b88b53561c504cee` |

The current banner visibly uses larger stepped clusters, while the panel, button, and slot retain finer rail/stone texture in their source images. Because their intended display sizes differ substantially, this is an observation to resolve through a matched-size comparison, not a measured pass/fail result. The source files contain no declared native-grid metadata, and none has DPI metadata. Do not use their equal/unequal PNG sizes as the grid contract. These hashes identify the candidates inspected; repeat measurements if a candidate changes.

#### Original proposed compliance checklist (historical)

1. Add `native_width`, `native_height`, measured source region, draw sizes, sampling method, and source hash to each component's manifest. These native dimensions are currently **TBD**, not silently inherited from PNG dimensions. State whether the native representation is an authored low-resolution derivative or an explicitly quantized runtime source. Preserve the raw generation in either case.
2. Assemble a review at the intended actual button, slot, diamond, banner, and panel sizes, beside the existing protected card and padded Host/Mastery icons. Keep live text separate. Show a native-pixel enlargement in addition to the actual-size image, so broad clusters, stair steps, palette, alpha, and fine texture can be judged without browser resampling obscuring them.
3. Verify consistent *apparent* pixel size between related frame components. An entire wide banner and a small slot need different grid dimensions to share comparable cluster scale. Protrusions, fixed corners, and rails must keep that scale through uniform drawing or documented slices; resizing a whole detailed painting with nearest alone is not evidence.
4. If a source remains too finely painted at the intended size, re-author/simplify or prepare a measured native representation while preserving the chosen silhouette. Do not change the camera, enlarge UI controls to hide inadequate readability, add a whole-screen pixelation filter, or degrade live text to force a match. A sampling preview is not itself approval of lost details.
5. Validate nearest/no-mips/clamp and correct Canvas color transfer in Unreal. A new material sampler must use the established linear-to-sRGB output transfer used by `M_UIIconPixel32`; a direct `DrawTexture` path already performs its own transfer. Do not apply both conversions. Verify focus/rarity masks use the same grid, bounds, and registration as their base frame.
6. Capture at **1600×900 and 1920×1080**, as required by the existing icon acceptance rules, plus the small/enlarged-text and ultrawide cases in the matrix below. Inspect at 100% screenshot size for flicker, seams, disappearing single-pixel highlights, halos, and mixed fine/coarse texture. Record exact source/native grids, display sizes, and capture paths. Automated alpha/UV/import checks and a generator's “pixel art” wording cannot substitute for that review.

The preparation-stage status was **pixel compliance pending; source candidates only**. It is superseded by the current runtime-integrated status, actual-size evidence and bounded review above. The implemented contract preserves measured source regions, proportional ornaments, fixed endcaps/plain rail crops, nearest/no-mips settings and the 32×32 icon budget without inventing an unrelated numeric native grid for border shells. Selection of v8 and the more-pixel banner alone was never treated as final runtime evidence or separate final user acceptance.

## Behavior and save protection

Retain all nine Settings categories: Gameplay, Loot Filter, Controls, Accessibility, Display, Graphics, Audio, Text, and Playtest data. Reset remains category-only; Back returns one level; ordinary preferences save immediately; Keep changes/Revert and the fifteen-second real-time display timeout remain intact. Loot filters hide labels, not items. Editable keyboard bindings and fixed controller guidance retain conflict/cancel behavior. Sharing consent must not change through Reset or visual review.

Preserve existing costs, conditions, drawbacks, disabled explanations, shared affix formatter, item/power/talent IDs, inventory protections, and transaction boundaries. Removing duplicate explanatory copy does not authorize removing distinct actions or altering rules. Campfire clicks preview; Select commits. Pending Forge choices continue to block incompatible transitions. Gear comparisons and keyword overlays must never pass their clicks through to purchases or salvage.

Before any future import/build/launch, save a scoped snapshot of the current working files and asset packages being changed, including uncommitted content; a Git commit alone is not a backup for excluded/untracked binary assets. Record source/asset hashes and the mapping before editing. Prefer new versioned package paths so reverting consumer code restores old assets without replacing them.

Before and after every process that could load player state, inventory file existence, size, SHA-256, and last-write time in these roots when present:

- `B:/Rogue/ProjectRogue/Saved`
- `B:/Rogue/ProjectRogue/Packaged/Windows/ProjectRogue/Saved`
- The resolved `%LOCALAPPDATA%/ProjectRogue/Saved` normal user location and any explicitly configured alternate live save root.

Protect `SaveGames` (including the `ProjectRogue_Profile_02` slot), `Reports`, `PlaytestReports`, `Telemetry`, and `Config/Windows` / `Config/WindowsEditor` `GameUserSettings.ini` and `Game.ini`. Compare file sets as well as hashes so new unexpected files count as changes. Store evidence under a fresh `Saved/Validation/UIOverhaul-20261013/...` label and use a fresh isolated `-UserDir` per run; never copy live profiles into it.

The existing unified runner snapshots project/packaged saves, reports, and `GameUserSettings.ini`; its coverage does not include every telemetry/config file or explicitly the normal LocalAppData root. Settings and launch runners cover more project/packaged categories, including `Telemetry` and `Game.ini`, but also need the external live-root baseline. Extend the future execution wrapper or perform a separate baseline; do not claim its built-in protected-file check covers unlisted paths.

On rollback, restore only the identified source/package changes from the scoped snapshot, remove only newly created allowlisted packages if necessary, and verify hashes. Do not reset the whole checkout or delete live save directories. Preserve failed validation evidence. Stop and investigate any live-state difference before another run.

## Validation gates and screenshot matrix

1. **Asset gate:** all source hashes/alpha bounds and import destinations approved; no text baked into reusable art; no clipped ornament; normal/focus dimensions match; tiny and large rendering preserve pixel density and seam-free edges.
2. **Native gate:** successful editor build and relevant automation tests; no source/asset load errors. Verify real runtime route coverage rather than only testing duplicated style constants.
3. **Rendered gate:** fresh in-engine captures, visible text and image review, hitbox/navigation checks, all nine Settings categories, and zero unexpected protected-file changes.
4. **Review gate:** compare rendered frames to v8/v4 and the old protected power cards. Record remaining issues and approval separately from test completion. A generated HTML gallery or zero overflow counter is not visual acceptance.

| Surface/scenario | Required evidence |
| --- | --- |
| Campfire | All four approved characters, calm idle animation, correct body scale, neutral traits, selection/focus, pending Forge, roster pagination fixture; no old ornate inner stack. |
| Equipment and tooltip | Empty/full inventory, all five rarities, focused/equipped/locked states, long affixes and drawbacks, two-ring target, compare/drag/filter/scroll, keywords. |
| Dealer | Normal/small/ultrawide, long comparison, disabled/affordable purchase, empty stock, paid refresh and selected target; verify distinct hit regions. |
| Forge and Salvage | Empty/selected/locked items, modifiers, outcomes, pending paid choice, protected Unique item, confirmation/cancel. Use transient fixtures for transactions. |
| Settings | All nine categories; keyboard conflict/cancel, sliders/switches, category Reset, display keep/revert/timeout, title/lobby/pause entry, Playtest data status. |
| Title/consent | Animated title, focused entries, Settings return, fresh isolated consent and remembered accept/decline behavior; no telemetry delivery. |
| Powers and talents | Existing acquisition/upgrade/required Evolution cards unchanged, long/subtitle-empty fixtures, reset/locked/read-only talent detail, keyword overlay. |
| Other menus | Difficulty/destination, blessing capacity/blocked state, quests/story graphs, upgrades, pause, in-run Powers/Passives/Weapon Upgrades/equipment/talents. |
| World interaction | Shrine/spring/fruit affordable and insufficient Life, altar/trial/reliquary/oracle/bell and other shared drawers, keyboard/controller prompt art. |
| Results | Defeat, victory chapters I–III, retreat, damage/build/loot pages, long details, empty result and save failure fixture; no actual EndRun or reward/save transaction. |

Use 1920×1080 normal text as the primary comparison; 1280×720 and 1600×900 at 1.35 text scale for crowding; 2560×1080 at 1.35 for ultrawide alignment. Inspect the largest supported configuration where layout rules actually differ. Test pointer, keyboard, and controller focus separately; a fixture drawing a controller glyph is not evidence of navigation on a real controller. Every moved control needs a matching visual/hit rectangle and correct safe-area/scroll behavior.

Existing native coverage to run after implementation includes:

- `ProjectRogue.UI` (Dealer reading/action separation, run overview read-only navigation, full-viewport backgrounds, destination wrap, keyword history and transaction blocking).
- `ProjectRogue.Settings` and `ProjectRogue.Audio` (nine categories, persistence, binding safety, display timeout/recovery, volume clamp/restore).
- `ProjectRogue.Dealer` (stock, atomic purchase/rollback, persistent receipts, paid refresh).
- `ProjectRogue.Progression.FilteredSalvageAtomicityAndSharedProtections`, `ProjectRogue.Progression.SharedGearAcrossCharactersAndForge`, and `ProjectRogue.Progression.VersionNineSharedInventoryMigration`.
- `ProjectRogue.Animation.ApprovedCharacterAliasesClipsAndReleaseTiming` and `ProjectRogue.Animation.ApprovedCharacterPixelScaleAndFootAnchors`.
- `ProjectRogue.LaunchMenu.SavedConsentAndMonotonicClock` and `ProjectRogue.LaunchMenu.AutomationRouting`.

Add focused regression assertions only where the overhaul changes a contract: explicit protected-card dispatch, rim hue/focus/equipped layering, common content bounds, and moved hitbox layout. Rendered tests must still catch distorted ornaments, seams, alpha halos, and unreadable contrast.

One existing validation assertion requires a deliberate migration: `Source/ProjectRogue/RogueUnifiedUIAudit.cpp:789` currently requires the loaded `MenuBanner` to be exactly `2172×724`. Once the new banner is approved, replace that obsolete size assertion with the new manifest's source dimensions and sampling requirements. Keep its real-resource/nearest-filter checks; do not remove validation merely to pass. Likewise, update expected layout bounds only when the corresponding layout contract changes, while retaining the action-separation and overflow checks.

## Original execution examples — historical preparation handoff

These example labels are preserved for provenance, not instructions to rerun or overwrite completed evidence. Actual final run labels and reports are in `Saved/Validation/UIOverhaul-20261013/Summary.json`; initial `Menus01` and `Polish01` images predate spacing repairs, and `Settings01/Standard` was cancelled before captures.

Run from `B:/Rogue`. Do not launch two ProjectRogue processes concurrently. Use new labels on retries; existing runners deliberately refuse reused evidence. Build/import only after the final asset manifest and production implementation are ready.

Editor build:

```powershell
& 'B:/Unreal Engine/UE_5.8/Engine/Build/BatchFiles/Build.bat' ProjectRogueEditor Win64 Development 'B:/Rogue/ProjectRogue/ProjectRogue.uproject' -WaitMutex -NoHotReloadFromIDE
```

Native tests can use an isolated `UnrealEditor-Cmd.exe` process with `-unattended -NullRHI -nosound -nosplash -nop4`, `-UserDir`, `-abslog`, `-ExecCmds="Automation RunTests <verified test names joined with +>"`, `-TestExit="Automation Test Queue Empty"`, and `-ReportExportPath`. Use `Scripts/run_lobby_native_review.ps1` as a process/provenance example only: its hardcoded test selection is not this overhaul suite. A new bounded wrapper should record the selected test list, PID/start time, exit status, reports, and protected-file baseline. `-NullRHI` is suitable for these native logic tests, not UI image validation.

Production HUD captures (run each only after the preceding process has finished and its report has been checked):

```powershell
& './ProjectRogue/Scripts/run_unified_ui_review.ps1' -Label UIOverhaul13Baseline01
& './ProjectRogue/Scripts/run_unified_ui_review.ps1' -Label UIOverhaul13Menus01 -InteractiveMenusOnly
& './ProjectRogue/Scripts/run_unified_ui_review.ps1' -Label UIOverhaul13Rework01 -MenuReworkReview
& './ProjectRogue/Scripts/run_unified_ui_review.ps1' -Label UIOverhaul13Cleanup01 -CleanupReview
& './ProjectRogue/Scripts/run_unified_ui_review.ps1' -Label UIOverhaul13Polish01 -PolishReview
```

These modes are mutually exclusive per invocation. The runner uses offscreen rendering and isolated user directories; it returns process metadata immediately, not completion. Its suites have 24 baseline, 42 interactive-menu, 37 menu-rework, 26 cleanup, and 27 polish captures. Fixtures control their own resolutions; this runner has no global Width/Height parameters. A mode's existing fixtures do not prove every surface/resolution combination in the matrix; add targeted captures for any gap introduced by the implementation.

After completion, inspect each `Saved/Validation/UnifiedUI/<Label>/Report.json`, log, protected-file comparison, and actual images. Generate the review gallery using the existing summarizer, for example:

```powershell
& 'C:/Python310/python.exe' './ProjectRogue/Scripts/summarize_unified_ui_review.py' --report './ProjectRogue/Saved/Validation/UnifiedUI/UIOverhaul13Menus01/Report.json'
```

Settings uses its dedicated Start/Collect protocol (Collect only after the recorded process has exited):

```powershell
& './ProjectRogue/Scripts/run_settings_menu_review.ps1' -Action Start -EvidenceRoot 'Saved/Validation/UIOverhaul-20261013/Settings01' -Label Standard -Width 1920 -Height 1080 -TextScale 1
& './ProjectRogue/Scripts/run_settings_menu_review.ps1' -Action Collect -EvidenceRoot 'Saved/Validation/UIOverhaul-20261013/Settings01' -Label Standard
& './ProjectRogue/Scripts/run_settings_menu_review.ps1' -Action Start -EvidenceRoot 'Saved/Validation/UIOverhaul-20261013/SettingsSmall01' -Label LargeText -Width 1280 -Height 720 -TextScale 1.35
& './ProjectRogue/Scripts/run_settings_menu_review.ps1' -Action Collect -EvidenceRoot 'Saved/Validation/UIOverhaul-20261013/SettingsSmall01' -Label LargeText
```

Repeat with a fresh root at 2560×1080/1.35. The Settings review contains 17 captures covering categories and entry paths; verify the produced report rather than assuming the launch succeeded.

Fresh consent requires its own isolated launch review, not a fabricated unified-menu screenshot:

```powershell
& './ProjectRogue/Scripts/run_launch_menu_review.ps1' -Action Start -EvidenceRoot 'Saved/Validation/UIOverhaul-20261013/Launch01' -Label Fresh -Width 1920 -Height 1080 -TextScale 1 -FreshConsent
& './ProjectRogue/Scripts/run_launch_menu_review.ps1' -Action Collect -EvidenceRoot 'Saved/Validation/UIOverhaul-20261013/Launch01' -Label Fresh
```

The Start/Collect runners check recorded process identity and preserve existing evidence. Use their fresh isolated contexts; never approve consent, export reports, or perform paid/destructive actions against the user's real profile to validate a visual change.
