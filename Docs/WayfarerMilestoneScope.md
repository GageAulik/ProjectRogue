# Wayfarer pass — implementation scope

Approved 2026-09-11. Continue the existing Chronicles of Styx UE5 project.

- Compact artistic bottom-center health, portrait, and rechargeable-dodge HUD; smaller top timer; remove combat character/location/chapter labels and god/slain/obols/gear panel. Keep details in Tab and the run report. Use external imported art with proper alpha and comfortable margins.
- Circular upper-right minimap for player/facing, usable/consumed shrines and trials, gear, hearts, magnets, rare lightning and subdued clustered XP. Derive markers from bounded logical world records and support infinite streaming/rebasing.
- Two dodge charges, sequential recovery around five seconds, coherent stamina/charge modifiers and clear refill progress. B toggles manual cursor aiming while keyboard movement and menu interactions remain reliable. Slightly slower movement and reduced healing.
- Rime Ward fully absorbs one incoming hit after a longer unhit recovery period. The absorbed hit resets the timer. Separate simultaneous hits and damage ticks do not receive multiple free absorbs.
- Very rare Odyn's Lightning Bolt kills all currently existing hostiles including offscreen enemies and bosses, clears hostile projectiles/hazards, and processes each death/reward exactly once. Preserve allies, player, existing loot and future waves.
- Smooth enemy animation timing/facing, including spawn, hit reactions, pursuit and world shifting.
- Fourth playable character StyxWolf, The Exiled Wolf: an actual quadrupedal gray wolf with a sword gripped by its leather HANDLE between its teeth, guard and blade extending outside the mouth. This grip is mandatory in every portrait, animation frame and talent illustration depicting the sword-carrying wolf. Use the user's handle-grip reference, not the earlier blade-biting variant. Exclusive Sword weapon family, ordinary/unique/legendary gear, one cohesive 60-node talent tree with meaningful keystones and softly blurred blue/silver background. Preserve existing saves.
- Extra melee attacks divide the normal attack interval by (1 + bonus attacks), for Hoplite and wolf, instead of instant follow-up bursts. Ranged multishot stays ranged multishot. Synchronize damage, animation, descriptions and VFX.
- Added screenshot fix: audit the entire Tab UI for content leaking through borders. Keep icons, titles, rarity/rank labels, descriptions and decorative elements within their intended padded bounds; use explicit clipping as well as layout fixes. Validate long text and large reading scale.
- Keep all XP tiers at the latest small identical silhouette and color-only appearance.

The sword is rigid and straight: blade, grip and pommel share a continuous centerline, without a bend at the jaw. The latest wolf reference clarifies its natural four-legged silhouette and handle grip; apply this consistently to the final portrait, motion sheet and talent illustrations.

Compile locally and verify gameplay and rendered UI at normal and enlarged reading scale. Use isolated test profiles. Reopen the normal game and bring it into view when finished. No new shareable package is requested.
