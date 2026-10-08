# Original lobby prop family

Original bitmap artwork was generated with built-in ImageGen for the October 8,
2026 lobby overhaul. Reference-game recordings informed atmosphere, composition
and service roles only. No screenshot pixels or reference-game artwork are
imported into production.

Every generated original and complete prompt is retained here. `-Source.png`
files are immutable authoring originals. Production PNGs are measured,
aspect-preserving nearest-sampled native derivatives produced by
`Scripts/prepare_lobby_art.py`, with no stretched proportions or painted masks.
`Lobby-Manifest.json` records source hashes, dimensions, complete source bounds,
native occupied bounds, pivots and exactly 4.0 world units per native canvas pixel.
Props have genuine alpha; production coverage is binary and transparent RGB is
zero. `Sampling-Review.png` enlarges all production canvases equally for source
inspection. Actual in-game scale, projection, lighting and movement remain the
visual acceptance requirement.

The seven independent service objects are AchievementMirror, Forge, Dealer,
Armory, TalentShrine, BlessingAltar and DifficultyShrine. Column is a modular
architecture silhouette. Stone is an original quiet slate material surface;
the root scene provides real floor/wall/stair geometry rather than a flat
background. The approved eight-frame 64 px CampfireUI bonfire remains unchanged
for menus. `Campfire-World.png` is its measured 40 px-per-frame world derivative:
160×80 atlas, all eight real poses, stable ground anchor (0.5, 0.95), and a
160×160 world canvas. Nearest sampling preserves aspect and genuine alpha.

`-Emission.png` files retain only a subset of authored luminous color pixels.
Their alpha never exceeds the parent object's coverage. Runtime can animate
these narrow planes without adding generic glowing silhouettes.

Serialized import uses `Scripts/import_lobby_art.py`. It creates independent
`/Game/Art/Lobby` assets: nearest RGBA textures, no mipmaps or streaming, a sprite
receiver using all 36 established bounded light identities, an emission parent,
and an independent clone of the lit ground material. The ground tile samples
64 native cells over 256 world units. Existing global environment, expedition,
character and menu assets are preserved.

The first in-game review found the repeating paving too bright and busy.
`M_LobbyStone` therefore compresses its color before the existing light receiver:
`Base = lerp(StyleTint * float3(.026,.037,.052), Base * .70, .34) * lerp(.55, 1.0, saturate(abs(SurfaceNormal.z)))`.
The mesh's authored Tint preserves architectural color and tread differences;
world surface normals darken vertical sides and risers relative to top faces.
The original stone texture, native four-unit grid and all established light
inputs remain unchanged. Re-import replaces the earlier quiet-color prefix
idempotently and reuses existing graph inputs.

The common view remains orthographic pitch −50°, yaw −45°, with projected ground
edges near ±37.45° and upright verticals. The world-only post-process prototype
is a separate finishing comparison; these native assets remain required.
