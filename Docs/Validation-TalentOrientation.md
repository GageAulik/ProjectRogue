# Talent progression, connections and spell facing — 2026-09-11

## Changes

The reported Hecate save contained seven learned talents, below the existing 30-talent cap. The blockage came from AND requirements at branch merges and ordinary bonus nodes with no onward connections. Each incoming link now offers an alternative entry: any one learned parent unlocks the child. The catalog retains every old link and adds continuations from ordinary leaves. All 180 IDs, prices, version-five save data, allocation limits and exclusive keystone pairs remain unchanged.

The selected-talent panel explains the rule, lists up to four incoming talents, distinguishes learned parents, and lets the player click a parent to inspect it. Learning remains a separate button/Enter action. Small pointer movement does not begin a pan until it exceeds six screen pixels.

New original imported bronze rail, arrowhead and socket artwork replaces the plain connections. Orthogonal paths route around node frames, with selected incoming paths drawn last. Rails repeat at their original aspect ratio and all graph drawing/hitboxes stay within the clipped viewport. Original PNG and generation provenance are in `ArtSource/TalentUI`.

Spell orientation now follows the authored row: true floor discs lie on the ground; flames, shields, souls, waves and other upright subjects keep their vertical facing; traveling streaks follow projected flight direction. All three base dodges and their trails retain one art orientation across eight movement directions. Upright standing effects have their base above terrain. Chaining projectile art turns on the same frame as its trajectory. See `VFXAudit.md` for the facing table.

## Completed verification

- Editor build succeeded after source and asset integration.
- Full native suite: **33 passed, 0 warnings, 0 failed**. Report: `Saved/Validation/NativeTalentOrientationFinal/index.json`.
- Catalog/purchase coverage includes all 180 nodes, all 264 incoming links, 972 ordinary-node/keystone combinations, 72 allowed ordered keystone pairs, modifier effects, allocation/respec gates and prior version-five fixtures for every character.
- The exact Hecate path is tested through Unseen Legion without buying the opposite lane, with continued progress into Bell of Command. One-lane builds survive save/reload.
- Geometry checks cover every visible connection and reject lines crossing another node's clearance rectangle.
- Native orientation checks include 24 actual class/direction dodges, 64 school/direction projectiles, real chain/homing turns, projected links, sky lightning, upright effects, ground rings, pause and world rebasing.
- Rendered editor game at 1600×900, 135% text: **767 checks passed, 0 failed**, 540 center clicks covering all 180 nodes at three zooms, 32 fresh screenshots. Report: `Saved/Validation/TalentAudit/Editor1600Final/Report.json`.
- Visually inspected the full-tree view, focused locked-node detail, all-four-parent Hecate continuation panel, fixed-facing Blink gallery and mixed orientation gallery. Text and graph art stay within their intended bounds. The exact seven-node Hecate build purchased Unseen Legion and Bell of Command via the actual rendered Learn button.
- Windows Development build/cook/stage/archive succeeded. Log: `Saved/Logs/Package-TalentOrientation.log`.
- Packaged game at 1600×900, 135% text: **766 passed, 0 failed**, 540 center clicks, 32 fresh captures. Report: `Packaged/Windows/ProjectRogue/Saved/Validation/TalentAudit/Packaged1600Final/Report.json`. The packaged Bell of Command capture confirms the new connection art and the successful ninth talent purchase are both present.
- Packaged game at 1920×1080, 100% text: **766 passed, 0 failed**, 540 center clicks, 32 fresh captures. Report: `Packaged/Windows/ProjectRogue/Saved/Validation/TalentAudit/Packaged1920Final/Report.json`. Visually inspected the four-parent continuation panel at this size as well.

## Validation method and limits

The opt-in `-RogueTalentAudit -unattended` driver uses explicitly transient funded profiles. It dispatches actual native AHUD clicks at rendered screen coordinates after settled frames, checks selection and purchase outcomes, and captures the game. Controller polling is disabled during these probes: this does not claim OS mouse or physical drag-gesture testing. The suite exercises fit, 85% and 150% tree zoom for every node, clipped viewport edges, locked and exclusive choices, learned-node inspection and read-only inspection during a run.

Initial test-only failures were corrected before final verification: the save fixture required a valid GameInstance owner, and the rendered fixture had to end its simulated run before returning to the sanctuary. Product assertions were retained.

The pre-change save hashes are recorded in `Saved/Backups/BeforeTalentOrientation/profile-hashes.json`. The ordinary player profile and four earlier profile/backup files were verified unchanged after native testing, packaging and both packaged audits. Final comparison: `Saved/Validation/TalentOrientationSaveHashes.json`. No profile reset or migration is needed.
