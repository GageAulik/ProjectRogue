# Approved implementation prompt — September 12, 2026

Implement the next gameplay and clarity pass for Chronicles of Styx. Prioritize strong mechanics, readable encounters and fun; choose assertive starting values and leave fine balance for playtesting. Follow PlayerFacingLanguage.md and preserve saved identities, inventory, talents and character progress.

## Latest melee requirement (supersedes the earlier target-cap proposal)

There must be **no target-count cap on melee hits**. Every enemy inside the actual attack shape, reach and terrain visibility must be hit once by that strike. Remove both explicit caps and hidden fixed-size candidate truncation. Remove ordinal full-damage/secondary-target falloff. Ranged projectiles retain their projectile, pierce and chain limits. Additional melee attacks remain evenly spaced through their attack cycle.

Replace talents, gear effects and divine powers that formerly adjusted melee target counts or secondary-target damage with useful damage, attack-speed or range effects. Preserve their stable IDs and purchased progress; update descriptions, comparisons, help definitions and tests. Keep ranged versions functional.

## Smarter summons

Ground summons should route around obstacles, detect stalled movement and blocked attacks, temporarily avoid unreachable targets, select reachable alternatives and regroup smoothly. Preserve health, lifetime and identity during recovery. Ghosts retain phasing. Melee summon attacks follow the same uncapped hit rule; ranged summon attacks retain projectile rules. Keep large armies performant.

## Memorable unique equipment

Add Earthsplitter, a sword trading slower attack cycles for stronger, longer and wider uncapped sweeps. Add Packwarden's Bond, a necklace supporting a smaller and stronger Alpha wolf pack. Wolf-specific benefits and penalties must not affect unrelated Hades summons. Provide distinctive art, concise truthful copy, normal drops, collection/equipment/forge integration, comparisons and save/load support. Extend named equipment beyond weapons instead of forcing the necklace through weapon-only validation.

## Distinct elites and harder enemies

Add or refine three distinct elite behaviors: directional defense with punishable openings, readable lane/area control, and a commander supporting nearby enemies. Use visible warnings, recovery opportunities and coordinated attack budgets. Improve elite XP/obol/equipment rewards. Increase ordinary-enemy, elite and boss pressure through initial health/damage tuning, aggression and encounter composition. Preserve readable responses and the existing pursuit mechanic.

## Alt inspection and shared glossary

Use dotted-underlined keywords across gear, collection, forge, talents, divine gifts and the Tab build screen. Hold Alt to temporarily reveal/release the mouse without changing B/manual aim. Capture the visible item tooltip and comparison character context, or the first eligible source hovered while Alt is held. Keep the source anchored while moving away. Click a keyword to open a stable definition with further keyword links and Back/Escape navigation. Keep source and child panels usable while crossing between them, with bounded history rather than an unlimited stack.

Release Alt to end temporary inspection and restore the appropriate cursor state. Closing the screen or losing focus clears it safely. Inspection must consume input so underlying equip, drag, lock, favorite, forge, talent purchase, blessing selection and gameplay actions cannot fire. Include a small Hold Alt hint. Fit panels within the viewport and maintain margins, wrapping, scrolling and accurate per-word hit regions at normal and enlarged text sizes.

Use one stable-keyword registry and the naming guide for all definitions. Explain this game's mechanics: Strength adds basic attack damage, Stamina improves dodge recharge rather than adding charges, extra melee attacks are evenly spaced, and melee hits have no target-count cap. Support basic attacks, damage/range/speed, projectiles/pierce/chains, critical hits, dodges, cooldowns, summons, rarity/rank and relevant status effects. Keep normal copy short and deeper detail inside inspection.

## Completion

Verify dense melee crowds beyond the previous limit, terrain blocking and no duplicate strike hits; ranged limits; summon routing/recovery; real unique-item effects and persistence; elite tells and rewards; keyword traversal and input isolation, text margins and font scaling. Update conventions and validation notes. Compile and open the updated game in a visible, foreground window. Do not create a friend ZIP unless requested.
