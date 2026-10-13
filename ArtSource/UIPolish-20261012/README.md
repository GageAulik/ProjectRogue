# October 12 menu banner

Generated artwork and exact built-in image-tool prompts for this polish pass:

- [Final banner](MenuBanner.png), [generation prompt](MenuBanner-Prompt.txt),
  [final refinement prompt](MenuBanner-Refinement-Prompt.txt).
- [Flame sheet](../LobbyRestart/Asymmetric-Layers-20261010/FireAnimation-20261012/Flame-Loop-Source.png),
  [flame prompt](../LobbyRestart/Asymmetric-Layers-20261010/FireAnimation-20261012/Generation-Prompt.txt),
  [sampling manifest](../LobbyRestart/Asymmetric-Layers-20261010/FireAnimation-20261012/Animation.json).

`MenuBanner.png` is a complete replacement heading made with the built-in
image-generation tool. `MenuBanner-Generated.png` preserves the first result;
the two adjacent prompt files record generation and alpha cleanup.

The production PNG is unmodified RGBA, 2172 by 724 pixels. Runtime draws the
complete banner in one rectangle from (12,148), size (2148,376), omitting the
surrounding transparent canvas. Both bronze rails and both complete laurel ends
remain intact. No strips are stitched, painted over, or independently stretched.
Very faint generation residue below alpha 5 outside the silhouette is outside
the sampled canvas bounds. No raster repainting or alpha threshold was applied.

`Scripts/import_ui_polish_banner.py` verifies the source hash and imports
`/Game/Art/UIPolish/T_MenuBanner` with nearest filtering, preserved alpha, and no
mipmaps. `SelectionBannerArt` renders the whole asset; `MenuHeading` adds live
title text and meaningful subtitles below the lower rail.

Final source SHA-256:
`8254b1540447a75e4e796910da408de24681199a86ab3d3862ef6387b3ca9a81`
