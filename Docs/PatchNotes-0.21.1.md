# Chronicles of Styx — 0.21.1-motion

## Ashen Dunes combat presentation

- Added drawn animation frames for all five desert enemies, four champions and
  Talos: idle, movement, attack preparation, release, recovery and death.
- Hoplites brace and thrust; scorpions burrow, emerge and lash their tails;
  Lamias cast with distinct gestures; bronze enemies put weight into their
  swings and charges; Shades compress before lunging.
- Talos has distinct poses for Marching Ruin, Solar Lance, Falling Colonnade,
  Furnace Rings and its Overheated Core opening.
- Attack warnings use clearer outlines and quieter interiors, with separate
  shapes and movement cues for thrusts, sweeps, burrows, charges and spell paths.
- Curved projectile paths form continuous ribbons. Their warnings account for
  the player's collision radius and stop at cover; they clear when fired.
- Furnace Ring warnings form continuous bands with clearly open safe gaps.
- Falling columns fit inside their warned lanes without stretching the artwork.
- Animations and warnings follow the existing attack clocks and pause correctly.

## Close-range danger on both maps

- Every enemy can make a visible melee attack when you get close, including
  ranged enemies and bosses. Walking into an idle enemy no longer applies an
  instant, unannounced touch hit.
- Close attacks have preparation, one strike and recovery. Move outside their
  reach or dodge the strike; terrain blocks the hit.
- Added melee poses for the Spirit, Archer and Oracle. Existing melee-ready
  Shores animations remain in use, and desert shield guards now visibly thrust.
- Close attacks wait for existing special attacks and recovery to finish.
  Bosses still receive their scheduled opportunities to use their main patterns.

Enemy Life, existing attack damage and special timing, encounter schedules,
rewards and progression remain unchanged. Closing Rings retain their off-screen,
shoulder-to-shoulder arrival. The four playable heroes retain their presentation.
