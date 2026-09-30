# 0.18.1 — Restless Host

## Powers

- Stone Ward now circles clockwise, with a 50% faster baseline orbit. Its ranks
  grant 2, 4 and 6 stones; Wild Concord adds a seventh at maximum rank.
- Stones remain intact and strike every enemy they pass through. Separate
  contacts no longer wait for a hidden hit cooldown. Living Stone now improves
  orbit speed while retaining its Maximum Life benefit.
- Thornlash automatically aims each vine at a nearby enemy, regardless of weapon
  aim. Vines still pierce enemies along their actual paths.
- Branching Vines sends two weaker branches from each primary target. The
  artwork connects the player to each primary target and struck enemies to
  their branch targets, with growing, moving endpoints and corrected depth.

## Enemies and difficulty

- The first minute keeps its previous spawn rate. Pressure rises smoothly during
  the second minute, reaching twice the former ordinary spawn rate at 2:00.
- Enemy capacity increases from 180 to 360 at the base difficulty.
- New **Restless Host** difficulty: five ranks, each adding +10% ordinary spawn
  rate and +12% equipment rarity. Rank five supports up to 540 enemies and three
  times the old ordinary spawn rate after the opening ramp.
- Large intact skeleton shields physically block movement. Break a shield or
  defeat its owner to open a gap. Other enemies remain pass-through.
- Shield rings require complete placement and retain their formation until a
  genuine breach, rather than leaving empty spawn slots or dispersing on a timer.

## Artwork

- Four replacement helm icons use a padded atlas and coarse 32-pixel sampling.
- Basic arrows, thrown spears and staff bolts have new directional pixel art,
  with improved ground clearance and preserved projectile scaling.

Weapons still occupy no power slots. The two exploration scrolls and four
scheduled encounter scrolls, ordinary level-up rules, movement, dodge capacity,
and per-enemy health/damage are preserved.

Technical verification, performance measurements and remaining limits are
recorded in [Host milestone](HostMilestone.md).
