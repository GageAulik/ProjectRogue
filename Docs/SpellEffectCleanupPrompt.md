# Approved spell effects and combat cleanup

Implement this cleanup in Chronicles of Styx. The user approved all eight spell-effect concepts on September 15, 2026. Use ArtSource/Concepts/SpellEffects-20260915 as the visual reference; these are effects, not UI icons. Preserve stable power, character, item and save IDs.

## Approved effects
- Ember Fan: a connected yellow-orange fire cone, narrow at the caster and widening into a broad burning front. Its visible footprint follows the attack direction and reach.
- Cinder Trail: follow the user's latest direct reference: a thin dark-red ember trail with scattered tiny orange flames. Place patches about half as often as the rejected fire-wall version, leaving room between flame tongues while the ground footprints lightly overlap. Fade old patches into embers. Upgrades cover patch size, trail lifetime/length, damage and damage interval.
- Fault Line: a deep jagged fissure with fractured stone lips and small branching cracks. Reveal it along the actual advancing hit front, anchored to its cast position and direction.
- Granite Ring: a complete stone shockwave cascading outward in a circle. The world-space circle is projected by the approved camera; it stays anchored at the cast location and tracks the damaging radius.
- Moon Scythe: a silver-white crescent with pale lilac edges and a short violet wake, aligned to its directional sweep.
- Pestilent Bloom: retain the approved purple flowers, olive-green growth and low decay wisps.
- Frozen Spikes: a brief readable frost warning followed by an upright eruption of jagged blue-white crystals.
- Searing Brand: compact molten orange rune cuts with ember-red edges and short flames on the struck target.

## Gameplay and presentation
1. Replace generic projectile dots with readable authored projectile art. Titan's Reach must visibly enlarge affected basic attack projectiles and their corresponding collision exactly once.
2. Make every third successfully released Hoplite basic attack a traveling spear, replacing that melee strike. Preserve all fifth/sixth attack counters, weapon upgrades, critical hits, procs and damage ownership.
3. Move Keiana's sword-swing artwork slightly forward without extending the actual melee reach.
4. Stone Ward rocks stay intact and orbit counterclockwise. Each rock uses a controlled per-target hit interval. Replace Living Stone's obsolete reform benefit with a useful matching improvement while retaining its health benefit and saved identity.
5. Cinder Trail follows distance traveled, does not accumulate while stationary, does not cross blocked terrain or teleport gaps, and has bounded patch counts. Overlap must not multiply damage.
6. Fault Line and Granite Ring hit each target once per cast. Visuals and damage use the same position, direction and progress.

## Icons and tooltips
- Make new power, weapon-power and helm icons match the coarse pixel scale of the existing game.
- Correct art placement inside the 45-degree diamond UI frames, with clean padding, no neighboring atlas-cell bleed and no square backing covering the border.
- In the Tab build menu, support hover tooltips for equipped powers, the free weapon power, passives and weapon upgrades. Show actual current ranks, rarity, effects and upgrade state. Keep tooltips on screen at standard and enlarged text sizes.

## Constraints and completion
Keep the approved 50-degree game view, ground anchors, current progression, six power slots, free weapon power and unlimited passives. This pass does not introduce a different power-acquisition system. Preserve existing unrelated work and player saves.

Import production assets with genuine transparency and crisp pixel sampling. Record the generation prompts, source files and approval versus implementation status. Validate relevant combat, lifecycle, projection and menu behavior, review the game at 720p/900p/1080p and enlarged text, and produce an updated playable Windows build. Do not describe concepts or source generation alone as completed integration.
