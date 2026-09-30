# Enemy caster ember bolt

`EmberBolt.png` is the original generated RGBA sheet, preserved without bitmap
editing. `GenerationPrompt.txt` contains the complete generation prompt.
SHA-256: `6ae27cb2e6cd9019c84655c9782d8f94fb60b0f6dd7c763ebb4f3b90d6e7789c`.

The actual sheet is **1254×1254**, despite the requested 1024-square layout.
Equal quarters would cut the first pose and include its pixels in the second.
`ArtMeasurements.json` records four separate measured 448×224 crops and the
stable bright-core anchors used by `RogueCasterProjectileArt.h`. All thresholded
silhouettes fit within their crop, with no neighboring-frame pixels.

The production material enforces **32×16 sample centers**, nearest filtering,
no mipmaps, and an alpha cutoff of 0.08. Four poses flicker at 10 frames/second.
The same fixed core is kept on the projectile's projected collision location
through each frame and travel heading. The approximately 192-source-pixel flame
head maps to a 32-unit diameter; the existing hit radius remains 16. The full
tail-bearing quad is 74.67×37.33 world units. Ground clearance follows the camera
ray, so it does not displace the projected core. No added bloom, trail actor,
damage, collision, speed, lifetime, targeting or elemental change accompanies
the artwork.

Only ordinary casters (kind 2) and elder casters (kind 11) request this body.
The Warden's soul shots, enemy arrows and the player's purple staff bolts retain
their distinct art. The hostile body remains visible at minimum optional-effects
strength; a missing production material never exposes the full-resolution source.

Import with `Scripts/import_caster_projectile_art.py`. It records its own asset
paths and source hash in `Saved/CasterProjectileArtImport.json`.

Validation hooks:

- Native test: `ProjectRogue.Art.CasterProjectileAnimationPreservesCombat`.
- Render flag: `-RogueCasterProjectileVisualAudit -RogueCasterLabel=<label>` with
  `-unattended -RogueNativeAutomation` and a disposable `-UserDir`.
- Render output: that user's `Saved/Validation/CasterProjectileVisual/<label>/`.
  Three scenes cover eight headings, four frame poses beside existing purple
  staff art, and the real ordinary/elder caster firing path. Run at 1600×900 and
  1920×1080. The fixture automatically exits and cannot save a persistent profile.

Source inspection, crop validation, asset import and the native combat/animation
test passed. Packaged Shipping render reviews at 1600×900 and 1920×1080 each
passed 61 assertions. All six screenshots were inspected at gameplay size:
eight headings retain a centered rounded head, all four frames keep their tails
inside the crop, the effective detail matches the existing staff projectile,
and both real enemy firing paths display the ember artwork without a square
background or clipping. Reports and captures are in
`Saved/Validation/Refinement191/Ship1600-01User/` and `Ship1920-01User/`.
The original source hash remains unchanged.
