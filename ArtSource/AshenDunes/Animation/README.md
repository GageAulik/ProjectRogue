# Ashen Dunes authored animation sources

Ten unchanged built-in image-generation outputs, with their exact prompts, add
168 distinct poses to the Ashen Dunes roster. The nine ordinary/champion sheets
use 16 poses each; Talos uses 24. These extend the existing roster identities,
Greek bronze/ochre palette and fixed 50-degree oblique presentation. Production
sampling remains 48 pixels for ordinary enemies, 64 for champions and 80 for
Talos. The large source dimensions are not permission to display finer detail.

`Measurements.json` records source SHA-256, dimensions, measured alpha regions,
fixed canvas dimensions per creature, foot/body pivots, dominant drawn direction
and recommended movement frames. `measure.py` reads alpha only and writes this
metadata; it never changes a source PNG. Alpha at or below 140 is excluded, in
line with the material's 0.55 alpha cutoff. Transparent pixels may retain RGB;
their color is not a background and must not be made opaque.

Each frame's `rect` is an in-bounds X/Y/width/height source rectangle. `pivot`
is a pixel position relative to that rectangle. `alphaBounds` is an exclusive
global left/top/right/bottom rectangle. Use that clip rectangle in the sampling
material: some spear/tail poses cross their nominal grid boundary, and the fixed
canvas can otherwise include neighboring alpha. The own silhouettes do not
overlap. Measured foreign alpha after this clip is zero for all 168 frames.
Do not slice an assumed equal grid or resize each frame to its own silhouette.

Frame order for each 16-pose sheet:

- 0-1 idle; 2-3 movement.
- 4-5 primary anticipation; 6-7 primary release.
- 8-9 recovery; 10-11 secondary anticipation.
- 12 secondary release; 13 secondary recovery; 14-15 death.

Talos frames: 0-1 idle, 2-3 movement, 4-7 stomp, 8-11 chest beam,
12-15 column command, 16-19 furnace ring, 20-21 exposed-core exhaustion,
22-23 death. Attack groups contain two anticipation poses, release and recovery.

All sheets are drawn facing left (`nativeFacing=-1`). Ember Lamia's primary
casting arm extends right in frames 4-8, so those frames carry an explicit +1
direction override; her secondary staff strike extends left. Bronze Guardian's
frame 2 lifts its hammer during its step and could be mistaken for a wind-up;
the recommended movement loop uses frames 0 and 3 instead. These authored
poses preserve distinct shield charge and hammer-slam silhouettes.

Source inspection and metadata checks do not establish gameplay readability.
Review the integrated animations at normal gameplay scale, including pivots,
mirroring, impact-clock synchronization, crowd overlap and reduced effects.
