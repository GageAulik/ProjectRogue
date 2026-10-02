# Chronicles of Styx — 0.25.1 Refinement

## The Mourning Causeway

- Restored enemy health bars and ground shadows throughout Chapter III, including the new enemy roster.
- Added raised stone parapets, capped posts, corner returns, thick bridge sides, connected piers and open arches above the Styx.
- Replaced the repeating gold floor pattern with worn limestone. Deeper jade currents, drifting mist and ruins give the bridge more depth.
- Preserved the existing playable routes, encounters, rewards and combat balance.
- Funeral Processions now navigate the bridge's gaps at normal frame rates while keeping their assigned positions and the openings left by defeated enemies.
- Idle Mourning Idols far outside the player's view can leave the world to make room for ordinary reinforcements. This grants no kills or rewards. Nearby enemies, committed attacks and scheduled encounters keep their normal rules.

## Combat and Power Scroll fixes

- Fast bow, staff, thrown-spear and ordinary summon attacks retain every earned Echo. Later attacks no longer replace an Echo waiting to fire.
- Echoes preserve their captured damage and cannot create further Echoes or secondary effects.
- Revisited Power Scrolls honor paid locks. Opening or cancelling a scroll does not expire a reservation; choosing a Power advances its lifetime. Renewed locks preserve the exact offer and rarity.
- Power Scroll lock messages correctly refer to the next Power Scroll. Artemis' Last Light now describes its delayed Echo and actual damage bonus.
- Optimized lightning target searches and hit delivery in dense crowds, preserving damage, target order and chain limits.

## Validation and known limitations

- The native suite has 320 distinct tests with passing final results. The broad run passed 319 tests and exposed a Dunes formation regression; the correction then passed both affected movement tests. Four historical save profiles passed migration and reload checks without modifying the original saves.
- All six default maximum-investment lightning samples completed under the original time limit. Storm Sovereign's 250-enemy sample fell from 118.14 to 41.46 seconds with identical damage, contacts, casts and target coverage. These are headless audit timings, not gameplay frame-rate measurements.
- Causeway visual checks include 94 captures at 1600×900 and 1920×1080. Dense combat can still obscure some health bars through overlap. Sustained performance, animation continuity and complete expedition pacing still need human playtesting.
- The nine Legendary-only parent powers still have no Evolutions. Ordinary powers of Legendary rarity remain eligible after three successful improvements.
- Existing save identities and progression are preserved. Packaging verification does not replace a playable-build smoke test; the game is not launched automatically.
