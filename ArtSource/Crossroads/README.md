# Crossroads artwork

Original production assets generated with the built-in image-generation tool.

- `MenuAtlas.png`: eight illustrated menu scenes. The exact final prompt is the
  MENU ATLAS section of `GenerationPrompts.txt`.
- `WorldAtlas.png`: corrected quest pedestal, pomegranate tree and Shady Dealer.
  The exact final prompt is `WorldAtlas-Revision02-Prompt.txt`. Source dimensions,
  region bounds, anchors and base-angle measurements are in
  `WorldAtlas-Revision02-Measurements.json`.

Source pixels and RGBA alpha are retained unchanged. Runtime materials select
coarse square pixels; world sprites use measured regions at their original aspect
ratios, matching the fixed pitch -50 / yaw -45 camera. The world material shares
the environment's local-light receiver. Menu backgrounds remain unlit for
consistent legibility.

`WorldAtlas-Revision01.png` and `RejectedWorldPerspective-Reference.jpg` document
the user's rejection of the first props' shallow angles. They are not production
assets. Two intermediate image edits produced opaque checkerboards and were
discarded; the final regeneration has genuine transparent alpha.

In-game review and tester packaging evidence: `../../Docs/Validation-Crossroads.md`.
