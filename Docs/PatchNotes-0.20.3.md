# 0.20.3 — Slower progression

- Permanent character levels now use a gentle exponential XP curve: 200 XP
  for the first level-up, with each following level costing about 6.7% more.
  Reaching level 50 requires **68,633 XP**, up from **34,300**, approximately
  doubling total progression at the same XP earning rate.
- Ordinary XP earned during a run is reduced by **25%**. Existing XP bonuses
  still apply, including the **+0.25% per completed quest** bonus. Fractional
  XP is retained between pickups.
- The Fruit Tree continues to grant exactly one level. Permanent character
  XP rewards from completing a run keep their existing calculation.
- Existing saves preserve every character's level, talent points and progress
  toward the next level when moving to the new curve. Original saves receive
  an exact backup before migration.
