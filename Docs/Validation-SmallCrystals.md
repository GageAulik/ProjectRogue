# Small, color-only XP crystals — 2026-09-11

All five XP tiers share the first crystal's original image region and a 40-unit height, approximately 16.64-unit rendered width, and 28-unit halo. The original padded sprite had approximately 38 units of opaque visible height, so this restores a similar visible size. A dedicated material converts the unchanged source art to luminance before applying the tier color. XP values, drop weights, collection and magnet behavior are unchanged.

Validation completed:

- Local Development Editor compilation succeeded: `Saved/Logs/Build-CrystalSize.log`.
- Material import succeeded with no errors or warnings: `Saved/Logs/Import-CrystalMaterial.log`.
- Existing `ProjectRogue.Progression.ExperienceTierDistribution` test passed, including identical regions/sizes, distinct colors, deterministic drops and unchanged XP expectations: `Saved/Validation/CrystalSizeNative/index.json`.
- Existing rendered Pursuit audit passed 270 checks with zero failures at 1600×900: `Saved/Validation/Pursuit/SmallCrystalsReady/Report.json`. Its file snapshots confirmed player profile and settings preservation.
- Visually inspected `01-Five-Experience-Tiers.png`: all five small crystal silhouettes match and cyan, blue, violet, gold and crimson colors are distinct. Also inspected the crowded combat fixture.

The first editor run after creating the material displayed only the halos in the earliest gallery shot while the new shader loaded; its later combat fixture showed the crystals correctly. The repeat run with the compiled shader cache showed every crystal immediately in the first gallery shot. The first run's structural checks alone did not catch that transient visual omission; the final gallery was inspected directly.

The user explicitly authorized ending the active run for this restart. No new shareable package or save-format change was made.
