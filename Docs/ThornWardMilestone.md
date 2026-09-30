# Thornlash and Stone Ward contact revision

Stone Ward earns two, four, then six intact rocks at ranks 1–3. Wild Concord adds
one rock, for seven at rank 3. Its clockwise orbit is 112.5 degrees per second
before Living Stone and power tempo modifiers. Living Stone grants +20% orbit
speed and +8 maximum health per rarity-weighted value. Stable saved IDs remain
unchanged.

Each rock damages each distinct physical contact. A continuous overlap cannot
hit every frame; leaving and entering again makes the next hit immediately
eligible. There is no target timer or hit-count budget. Swept orbital segments
cover every revolution and relative player/enemy movement. Previous enemy
positions rebase and reset with the stones, so co-moving overlaps cannot invent
extra hits, and an enemy crossing between updates is still detected. Off-screen
pursuit relocation explicitly discards only that enemy's history, preventing a
teleport from dealing phantom contact damage along its relocation path.
Stone Shards do not occupy a rock's
contact ledger. Terrain still blocks damage.

Thornlash selects up to three, four, or five distinct reachable enemies at ranks
1–3, independently of manual aim. Primary vines grow for 0.25 seconds, remain
visible for 0.55 seconds, and preserve full-damage piercing along their actual
segments. Each enemy is hit once per cast. Branching Vines lets each primary
arrival select two additional enemies within 100 range. Branches grow for 0.18
seconds, live for 0.4 seconds, and deal 40% damage along their actual paths.
Branches cannot branch again or replace a reserved primary/full-strength path
hit. Both ends follow their source and target throughout growth and lifetime.

The existing Pan artwork remains unchanged. Runtime regions use measured root
and tip points in the connected vine frames. Their projected positions match
the gameplay segment's start and growing endpoint. Depth clearance moves the
quad along the view axis, keeping the entire vine above opaque terrain without
moving either endpoint on screen or changing the camera. Invalid actors, blocked
paths, excessive range, completed lifetimes, and run reset release the links.

Added native checks cover clockwise rate, 2/4/6/7 counts, immediate re-entry,
continuous overlap, per-rock independence, 400 simultaneous contacts, long
updates versus fine updates, co-moving overlap, moving-enemy crossings, terrain,
manual-aim independence, all six branches,
delayed branch damage, source/target motion, pause, rebasing, invalid actors,
reset, and measured pixel endpoints in five poses across eight directions.
Existing Pan, evolution, and area coverage tests now describe the targeted
segments. The power checks passed in `HostNative03`; the cooked visual audit
passed all 86 checks in `HostShipVisual01`. See [Host verification](HostMilestone.md)
for complete results, saved captures, performance measurements and limits.
