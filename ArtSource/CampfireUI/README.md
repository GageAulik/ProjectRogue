# Original campfire menu animation

`Campfire-Generated.png` is the original transparent output of the built-in
image generator. `Campfire-Prompt.txt` preserves the complete generation prompt.
The source depicts a low stone fire ring with crossed wooden logs, coals, eight
different flame/spark phases, and no torch, brazier, character or backdrop.

`Campfire.png` is the nearest-sampled production derivative: 256×128 RGBA,
four columns and two rows, with eight fixed 64×64 frame canvases. Frames run
left to right on the first row, then left to right on the second row, at 8 fps.
`prepare_campfire.py` reproduces the derivative and geometry manifest without
painting over the generated art or synthesizing animation. Original alpha is
preserved by nearest sampling. All fire-ring baselines remain fixed.

For frame `i`, UV origin is `((i % 4) / 4, (i // 4) / 2)` and UV size is
`(0.25, 0.5)`. Every frame uses the same bottom-center ground anchor
`(0.5, 61/64)`. Measured occupied bounds, source bounds and checksums live in
`Campfire-Manifest.json`. Transparent padding prevents neighboring-frame bleed.

Run `Scripts/import_campfire_ui.py` through the project's Unreal Python editor
import workflow to create `/Game/Art/CampfireUI/T_Campfire` with nearest filtering,
no mipmaps and preserved alpha. This directory does not contain imported engine
assets until that script runs.

`Campfire-FirstFrame-Review.png`, `Campfire-SamplingReview.png`, and the looping
review GIF show the coarse derivative for inspection. The GIF has a black matte;
the engine texture remains transparent. Actual-menu screenshots are required to
judge the fire's size, motion and the separately rendered light on hero faces.
Sampling success is not a claim of visual approval.
