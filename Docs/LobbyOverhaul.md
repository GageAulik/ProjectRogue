# Authored lobby and pixel comparison review

October 8, 2026. Version 0.30.0-lobby.

## Scope

New authored lobby after the completed studio/main-menu sequence. The same
camera, saved identities, preparation services and expedition rules remain.
Death Must Die clips guide the arrangement and atmosphere; original generated
Chronicles of Styx props supply every new raster asset.

## Layout and art

`RogueLobbyLayout.h` shares the physical scenery, approach, arrival, navigable
court and pool bounds. The finite 800-unit-radius stone court has a substantial
base, broken temple perimeter and a connected lower landing. The upper mirror,
upper-right talents, left dealer/equipment, right Forge/blessing altar, lower-left
campfire and lower-right pool separate services around open ritual paving.

| Service identity | World entrance | Existing menu |
|---|---|---|
| DescentGate | Descent Pool walk-in | Destinations (0) |
| Armory | Armory | Equipment (1) |
| TalentShrine | Talent Shrine | Talents (2) |
| Memorial | Campfire | Campfire (4) |
| Forge | Hephaestus' Forge | Forge (5) |
| DifficultyLight | Golden Light | Difficulty (6) |
| BlessingAltar | Blessing Altar | Blessing Upgrades (7) |
| Dealer | Shady Dealer | Dealer (8) |
| Quests | Achievement Mirror | Achievements (9) |

All new props and the stone tile have 4 world units per native pixel. Their
individual canvas sizes, aspect-preserving alpha fits and foot pivots are in
`ArtSource/Lobby/Lobby-Manifest.json`. Eight original modular props, one original
stone tile and six exact authored emission subsets use nearest sampling, no
mipmaps and independent lobby materials. Sources/prompts and both earlier
border-framing revisions remain archived. This does not replace character art,
expedition art or the historical planned Spirit Wings illustration overhaul.

The world campfire reuses all eight original frames at 8fps through a measured
40-pixel/160-world-unit derivative; the existing 64-pixel UI atlas is unchanged. Available heroes
use their independent approved idle clips around it. The active character is the
walking player; its idle duplicate and contact shadow are hidden at the gathering. World-scaled sparse embers,
smoke, local light flicker and eight-Hz pool currents supply restrained motion.
The temple floor, stairs, rims and ritual ornament are original native geometry
and shader work. No lobby foreground parallax or camera-angle change is active.

## Interaction and departure

Only the current unframed key/action appears at bottom center. Controller A
interacts and left stick moves in the lobby; keyboard/controller activity changes
the glyph. The permanent movement/settings footer and direction hint are gone.
Pending Forge choice feedback remains. Internal menu art retains the approved
black/Greek frame style; broader UI redesign remains future work.

Inner-water entry opens Destinations once. Cancel restores the selected map and
requires leaving the outer 45-unit water guard. Confirmation cannot inherit the
key held to open a menu. Explicit Enter closes the menu and fades for 0.45s, calls
the established guarded StartRun once, then reveals the expedition over 0.3s.
Opening or canceling spends no resources or character selection. Locked chapters,
Forge pending choices, startup consent and duplicate starts remain guarded.

## Optional world pixel prototype

The selected default is Untreated after actual still and walking comparisons.
`r.Rogue.LobbyPixelMode 0` keeps that world; 1 selects Subtle and 2 Coarse.
The untreated state removes the camera blendable entirely. One nearest scene
sample after tonemapping operates only in the actual preparation lobby; startup,
art previews and expeditions are excluded. Canvas text, menu frames, input glyphs
and cursor keep full output resolution. The native asset scale is established
before this pass; the shader cannot fix mismatched asset density.

At normal 1500-unit camera width, 1920x1080 uses square 3px Subtle cells or 5px Coarse
cells. 3440x1440 uses 5px or 9px respectively, preserving horizontal FOV rather than
squeezing the image. The grid follows the current viewport/zoom and safely clamps
edge samples. A low-resolution world with nearest upscale is a separate future
comparison, not part of this one-sample finishing pass.

See `Docs/LobbyPixelReview.md` for reproduction and fixed-clock limitations.

## Validation

Final evidence is retained under `Saved/Validation/Lobby-20261008`:

| Run | Scope | Result |
|---|---|---|
| Native03 | Fourteen selected native regressions | 14 passed; 0 failed; 0 not run |
| Standard03 | D3D12/SM6, RTX 3090, 1920 × 1080, reading scale 1 | Passed; 0 audit failures; 180 motion frames |
| Ultrawide13501 | D3D12/SM6, RTX 3090, 3440 × 1440, reading scale 1.35 | Passed; 0 audit failures; 180 motion frames |
| GPU1080p01 | Dedicated hardware GPU timings, 1920 × 1080 | Four rounds of 300 samples; no disjoint records |
| GPUUltra01 | Dedicated hardware GPU timings, 3440 × 1440 | Four rounds of 300 samples; no disjoint records |

The native set covers actual court routes and long movement, stable nearby
prompts, all live services, pool entry/cancel/modal transactions, camera layer
and scenery lifetime, pixel grid edges/ultrawide density/lobby isolation, and
the existing opening/consent/run transitions. Actual game audits inspect all
eight station approaches and their real menus, and Destinations through the
pool. They confirm cancellation does not reopen in water, leaving rearms entry,
screen-coordinate Enter reaches the departure fade, expedition removes the
pixel pass, and a zero-reward outcome returns to the lobby. Camera width,
angle and position policy remain unchanged. Character, XP, obols, inventory,
equipment and talent ranks remain unchanged, and all sixteen protected existing
player files match their before-run hashes.

Final static comparisons show a correctly rendered square finishing grid in
all treated views: more than 99.95% of complete measured cells have uniform RGB
at both resolutions. Independent visual review selects the untreated authored
world: it retains sharper face/weapon details, mirror decoration and narrow
ritual/water lines. Subtle and Coarse remain development comparisons, with
Coarse losing the most small details. The bottom prompt stays sharp and
unframed. All nine ultrawide menus were inspected at enlarged reading scale;
their existing controls and descriptions remain readable, with no reported
text overflow. Art review accepts the final props, material palette and sampled
walking frames. Three unretouched comparison videos per visual run retain the
same walking route and production collision/movement.

Pool stills use a paused audit teleport fixture and may show a character contact
shadow lagging the teleport; normal walking grounding was reviewed separately.
The motion captures advance at a fixed 1/15-second world step and later
treatments start at later absolute animation phases. They support visual and
interaction review, rather than performance claims or synchronized particle
comparison. Earlier Standard01/Standard02 fixture captures are superseded by
the final runs.

The dedicated RTX 3090 runs use identical paused world/camera state, discard
120 warmup rendering frames per treatment, and bracket Subtle/Coarse with two
untreated baselines. At 1080p the observed whole-frame median differences are
+0.13565 ms Subtle and +0.11595 ms Coarse against a 1.53005 ms bracketed baseline;
at ultrawide they are +0.03265 ms and +0.03165 ms against 2.24255 ms. The 1080p
baseline changes by 0.0827 ms, and costs vary nonmonotonically with resolution.
These Development Editor whole-frame observations are not isolated shader
timestamps, measurements for other GPUs or a Shipping frame-rate guarantee.
The default untreated state removes the pass. Full medians, p95s, sampling
semantics and limitations are in `Docs/LobbyPixelReview.md` and the two hardware
`Report.json` files. Software rendering never supports a GPU-cost claim.
