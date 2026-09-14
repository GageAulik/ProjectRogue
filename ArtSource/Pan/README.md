# Pan artwork

Original art generated outside Unreal using the built-in ImageGen tool. Whole PNGs are imported without pixel editing, resizing, splitting, or background removal by scripts. Exact prompts are saved alongside the assets. Rejected candidates with opaque checkerboards are not imported.

- `VFXPan.png`: 8 × 4 temporal frames: thorn travel, leaf impact, overhead bird loop, stone breakup/reformation.
- `AlphaWolf.png`: 4 × 4 quadrupedal wolf poses, without a weapon. Measured frame bounds and anchors are recorded separately.
- `PanIcons.png`: 4 × 4 original icons: eight Pan powers, Pan emblem, Titan's Reach, four wolf range talents, two supporting symbols.
- `CombatPortraits.png`: four isolated transparent character busts, including the wolf gripping a straight sword by its handle.

Unreal assets live in `/Game/Art/Pan`. The minion animation profile lives at `/Game/Art/Animations/DA_AlphaWolf`. Import reports record source hashes, alpha evidence, sampling settings and destinations. Source PNGs remain the authoritative originals.

The health and dodge wells use the existing externally illustrated Wayfarer fill textures clipped to their measured rounded openings. The frame is drawn at its original aspect ratio above these fills; the dodge trough is continuous, with a subtle divider between charges.

Each combat portrait now sits over its character's existing painted, out-of-focus tree background, cropped inside the gold portrait frame. The portrait PNG keeps true alpha; the inset scene prevents the game floor from showing through. This follows the user's final portrait clarification.

The combat HUD samples the wolf's head and shoulders from source rectangle `(790,650)–(1235,1221)`. It deliberately crops the long sword to center the wolf within the narrow frame. Other portrait views can still use the measured full illustration.
