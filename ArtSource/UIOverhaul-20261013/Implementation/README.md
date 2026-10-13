# UI implementation and review

The selected direction is the **v8 subtle Styx border**, based closely on the v4 design the user preferred. The later dense-vine experiments are superseded. The user subsequently authorized implementation: all five assets are imported and the shared runtime theme and menu consumers are integrated.

**Current status — October 13, 2026: runtime integrated and validated within the documented scope.** The final Editor build succeeded. `Native02` passed all 37 tests: 35 clean passes and two passes with warnings from transient fixtures without authored props. Rendered suites passed 3,906 checks with zero failures and produced 219 production PNGs across five unified-menu runs, three Settings runs and a fresh-launch run. All 181 protected files and five source hashes remained unchanged. This completes the bounded implementation/review work; it is not separate final user acceptance or a claim that every PNG was personally viewed. Evidence and exact limits are in `Docs/UIOverhaul-20261013.md` and `Saved/Validation/UIOverhaul-20261013/Summary.json`. Import provenance remains in `Saved/Validation/UIOverhaul-20261013/AssetImport.json`.

The October 13 follow-up asks for the reusable banner to be more pixelated. `Assets/MenuBanner.png` is that revised blank banner, with clearer pixel clusters and complete end ornaments. Use it for Campfire, Equipment and matching menu headers.

## Package contents

- Five separate RGBA source assets: ornate outer frame, blank banner, blank button, neutral trait diamond, neutral equipment slot.
- Measured dimensions, visible bounds, transparent margins, hashes and import properties in `Asset-Manifest.json`.
- A local component gallery in `Preview.html`, with live text examples and alternate backdrops.
- Whole-game source/screen inventory and safe cleanup candidates in `Surface-Inventory.md`.
- Exact integration paths, texture rules, protected behavior and validation matrix in `Integration-Validation.md`.
- `import_assets.py`, which imported the five versioned packages after validating frozen sources and properties. It still refuses to replace existing packages.

All images were generated with the built-in image tool and copied unchanged into this package. Source alpha and visible padding checks passed. Two images contain isolated alpha1 pixels at canvas edges; visible bounds use alpha>8 and preserve every original PNG byte. Button/banner center alpha is253, so use the intended dark backing. This is recorded rather than silently modifying the sources.

## Original rollout plan

The sequence below is the historical implementation handoff. Import, shared roles, runtime consumer changes and bounded validation are complete; the final report records actual review coverage and limitations. Its original test matrix is not a claim of exhaustive or human-device testing.

1. Snapshot the affected current working files and establish isolated validation/save baselines. Import into the new versioned asset directory only.
2. Add explicit frame roles so ordinary menu panels/buttons no longer borrow protected power-card textures. Keep full Power/Upgrade/Evolution paintings intact.
3. Implement Campfire as the first complete screen: live approved characters and fire, shared banner, neutral diamond traits, one Select action and matched hitboxes. Compare its actual engine render to v8.
4. Apply the same primitives to Equipment, Forge, Salvage and Dealer, including actual rarity rims and separate focus/equipped states.
5. Migrate the nine Settings categories, remaining sanctuary menus, tooltips, modals, pause/build/results and compact HUD chrome. Retain every setting and distinct action; simplify duplicate navigation/decorative containers only after access is proven.
6. Run the native and rendered checks in the validation document, including small/ultrawide layouts, large text, keyboard/controller navigation and unchanged protected player state.

## Fixed rules

The user specifically reaffirmed the established pixelation standards during
preparation. Equipment/power glyphs retain the documented32×32 effective budget,
measured regions and12–15% per-side padding; nearest filtering alone does not
enforce that budget. No universal numeric native grid exists for borders/banners.
Their apparent density must be compared at matching final display sizes. Do not
apply character world units or a full-screen pixelation pass to UI artwork.

Preview.html includes the actual existing equipment icon0 crop (41,46,251,251),
sampled at32×32 with alpha≤20 discarded. The square uses the existing.76 fit.
The initial.720 diamond fit touched the new diamond rim during browser review;
the preview now fits the opaque glyph extent inside the measured opening rather
than clipping its spear tip. Runtime integration must use this per-shape fit
principle for every icon, not assume the old socket's fit matches the new frame.

- Preserve the selected palette and subtle border details. Do not reintroduce v5–v7 vine density or floating corner focus chevrons.
- Gear rims communicate Common gray, Magic blue, Rare gold, Unique orange and Legendary red. Focus brightens the actual rim without changing rarity; the equipped badge is separate.
- Trait frames are neutral diamonds; icons and text remain upright. Titles, stats, descriptions, prices and state are live content.
- Use the complete ornate silhouette at its intended proportions. Do not stretch creature heads, cloth, lanterns, sword or laurel ends through arbitrary nine-slices.
- Preserve original icons/characters, camera, saves/IDs, gameplay conditions, transaction rules and all settings. Keiana remains `StyxWolf`.
- The preserved frame/control sources are now integrated and have documented runtime-size review. Completion of that review is not separate user approval of the final engine renders.

## Current limits

The import, runtime changes and bounded validation are complete. The shared renderer uses whole proportional outer frames/banner/diamonds/slots, fixed button endcaps with a plain center, and compact panels derived only from undecorated rails. Text, character poses, fire, values, focus and actual rarity remain live layers. Initial captures exposed endcap/text and hammer overlaps; corrected controls were rebuilt and verified in fresh captures. Exact reviewed images are recorded in `Saved/Validation/UIOverhaul-20261013/VisualReview-Final.md` and `Settings-VisualReview.md`. Source checks alone are not visual evidence, and the 219 PNG count is not a claim that reviewers viewed every image.

The final build log is `Saved/Validation/UIOverhaul-20261013/Build-Final-Succeeded.log`; native evidence is `Native02/Report/index.json` beneath the same validation root. The evidence does not certify every viewport/string, human keyboard/controller hardware operation, gameplay balance, or a rebuilt packaged release. Production-rollout readiness in the manifest refers to this bounded implementation contract, not new user acceptance.

The importer checks hashes, RGBA dimensions and exact allowlisted destinations. It created only five packages under `/Game/Art/UIOverhaul20261013`, refuses existing packages, and recorded provenance in `Saved/Validation/UIOverhaul-20261013/AssetImport.json`. That report is historical import evidence, not a runtime visual pass.

`inspect_assets.py` now checks measured source fields against the existing manifest without writing it. `--write-manifest` creates a manifest only when none exists and refuses replacement. Integration status, descriptions and review evidence are preserved; a source mismatch fails without rewriting them.

Exact generation instructions are in `Asset-Prompts.txt` and `Banner-Pixel-Refinement-Prompt.txt`. Original review PNGs and every earlier iteration remain preserved.

