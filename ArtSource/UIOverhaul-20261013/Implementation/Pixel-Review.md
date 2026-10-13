# Pixel review — source evidence and runtime status

Reviewed October 13, 2026. All five assets are imported and runtime integrated; bounded validation and the documented visual reviews are complete. The final Editor build succeeded. `Native02` passed 37 tests with zero failures (35 clean passes and two passes with warnings from transient fixtures without authored props). Rendered suites passed 3,906 checks with zero failures and produced 219 production PNGs; 181 protected files and all five source hashes remained unchanged. The source/browser checks below remain preparation evidence, distinct from the actual-render evidence in `Docs/UIOverhaul-20261013.md` and `Saved/Validation/UIOverhaul-20261013/Summary.json`.

## Rules verified in the existing project

- Equipment/power glyphs:32×32 effective samples, actual measured regions,12–15% per-side display padding, nearest enlargement, no high-detail loading fallback. Authority: Docs/ArtDirection.md, Required pixel-art acceptance rules; RogueScarcityItemArt.h; import_power_icon_sampling.py.
- Ornate frame/banner/button shells: no universal numeric native grid is recorded. Compare apparent clusters at equal displayed sizes; use genuine alpha, complete silhouettes, nearest sampling and no mipmaps. Existing production banner retains its original generated source.
- Live lettering, cursor and character/world grids remain distinct. Character body40–43px and3world-units-per-pixel must not be applied to menu frames.
- Final manifest metadata records these distinctions and marks the bounded implementation contract ready for production rollout after the recorded engine checks and visual samples. This is not separate final user acceptance.

## Checks completed

Five unchanged generated RGBA sources passed hash/dimension, center-alpha and visible-padding checks via inspect_assets.py. The manifest records all raw/visible bounds and alpha counts. It does not pretend that a large source size proves logical pixel density.

The local browser preview loaded all five candidates and the original production banner at equal760px widths, with image smoothing disabled. Button300px, square80px, diamond90px and whole frame1100px were visually inspected. Text is live; full banner/frame ornament remains visible in the component layout.

The glyph diagnostic uses existing EquipmentIcons-Pixel icon0, crop(41,46,251,251),32×32 texel-center sampling and alpha<=20 discard. The square retains the existing.76 fit. The first diamond trial using.720 touched the new inner frame; it was corrected by fitting the glyph's opaque extent to the new opening. The whole spear remains visible and upright. This illustrates why square and diamond fits require independent checks.

## Completed runtime review and retained constraints

Actual-render review includes normal, small/enlarged-text and ultrawide samples across Campfire, equipment, Forge, Dealer, Salvage, Settings, run inspection, Results and other menus. Exact inspected images and findings are recorded in `Saved/Validation/UIOverhaul-20261013/VisualReview-Initial.md`, `VisualReview-Final.md` and `Settings-VisualReview.md`. Initial endcap/text and hammer overlaps were corrected, rebuilt and checked in fresh captures. No remaining defect was reported within those documented samples; this does not claim that every one of the 219 PNGs was personally inspected.

Ordinary Power/Pan glyphs use a32×32 texel-center triangle batch; Mastery retains its material sampler and no high-detail loading fallback. Preserve complete icon silhouettes and per-shape fit. The unchanged sources contain some alpha1 edge pixels, and button/banner centers are alpha253; the runtime uses their measured crops and proper backing. Whole ornaments preserve their proportions and compact panels use plain rail regions. No universal border/banner native grid has been invented from PNG dimensions or character scale.

The final build evidence is `Saved/Validation/UIOverhaul-20261013/Build-Final-Succeeded.log` and native evidence is `Native02/Report/index.json` beneath the same root. Completed automated/visual review is not separate final user acceptance, exhaustive viewport or string coverage, human-controller hardware testing, gameplay/balance certification, or a rebuilt packaged release. Any later art or layout change must repeat the relevant actual-size and alpha review.

Preview server is localhost-only and restricted to this Implementation directory with two copied reference images. The broader repository is not served. Open Preview.html directly if the local server is unavailable.

