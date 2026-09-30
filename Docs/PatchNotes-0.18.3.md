# 0.18.3 — Power Scroll visibility

- Off-screen Power Scroll icons now have a yellow outline around the scroll.
- Applies to both exploration scrolls and the smaller timed-elite scroll markers.

The outline follows the icon's existing fade. Scroll art, world pickups,
direction arrows, smooth edge movement and gameplay are preserved.

## Verification

- Windows Shipping build completed successfully.
- Packaged scroll review at 1920×1080: 68 checks passed, seven captures. Visually
  inspected the yellow silhouettes at both exploration and elite-marker sizes.
- Packaged moving-camera review at 1600×900: 300 frames and 3,159 checks passed.
  Covers the perimeter, nearby markers, pause/resume, zoom, approach, collection
  and retreat. HUD clearance includes the added stroke width.
- The original scroll source hash is unchanged. ZIP integrity and runtime-file
  checks passed. Review sessions use disposable profiles and exit automatically.

Reports are stored beneath `Saved/Validation/PowerScrolls/YellowStrokeShip01User`
and `Saved/Validation/PowerScrollMotion/YellowStrokeMotion01User`.
The package manifest is `Saved/Validation/ScrollOutline/Package.json`.
