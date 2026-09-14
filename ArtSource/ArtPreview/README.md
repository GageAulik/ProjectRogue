# Painted court asset study

Created for the approved September 12, 2026 isolated art preview. This is a
playable visual study of the illustrated, oblique Spirit Wings direction, not
a replacement of the normal sanctuary or run maps. See `Docs/ArtDirection.md`
and `Docs/ArtPreview.md` for scope and launch instructions.

## Sources

All five assets are original image-generator outputs made for this project.
The full prompts are preserved alongside them as `*-prompt.txt`.

| Asset | Use | Original generation |
| --- | --- | --- |
| ObliqueFloor | Planar slate court, moss and carved stone | exec-86f82e4b-784a-4946-a224-388ca4a8efa9.png |
| ObliqueArch | Ground-grid-aligned masonry, bronze and ivy | exec-e5197825-4e37-4647-ab70-e21414aa12a4.png |
| SpiritWings | Sixteen individual pale jade bird poses | exec-005de283-9bdb-4b95-9742-2e787a058eda.png |
| KeianaStudy | Quadrupedal wolf with a straight mouth-held sword | exec-16f14a67-778b-450d-ac93-49edda1e66fe.png |
| HopliteStudy | Armored skeletal sparring opponent | exec-6a1b2a10-e621-4f58-b173-b1dd74824b9b.png |

Original generator outputs remain in the user's generated-images directory.
The copied `*-Generated.png` files preserve the arch and birds before local
cleanup. Their generation attempts baked a checkerboard into RGB. The user
explicitly authorized Python background removal on September 12. Local cleanup
produces true alpha and preserves painted subject detail; metadata records
source and output hashes. The unused second alpha-generation attempts are
documented by their `*-Alpha-prompt.txt` files and were not imported.

The first arch (exec-fdbe6b51-86ad-444c-9100-a66a44a1c788.png) is preserved as
`ObliqueArch-Generated.png` / `ObliqueArch-FrontView.png`. The user corrected its
perspective: bases and lintel need to align with the paving grid, with upright
pillars. `ObliqueArch-Parallel-Generated.png` and its prompt preserve the
replacement source. `ObliqueArch.png` is the current cleaned version.

Character originals already have true alpha. Separate isolated atlases remove
neighboring-pose bleed without repainting or stretching the art. Their frame
metadata carries measured foot anchors and exact source hashes.

## Integration

`Scripts/import_art_preview_assets.py` imports only into `/Game/Art/ArtPreview`.
Textures use bilinear filtering, uncompressed color/alpha and no mipmaps.
Sprites use clamp addressing; the floor uses mirrored sampling at consistent
slab scale across the surrounding stone backdrop.
Arch footprint metadata is measured on its original 1254-square canvas. Bird
frame regions and body pivots preserve wing tips across uneven atlas cells.
Character study profiles are built by
`Scripts/import_art_preview_character_profiles.py`.

Sprite animation, perspective and final scale must be judged in the rendered
preview, not from the large source sheets. Bird Swarm remains the same power
with the same radius and damage clock; Spirit Wings is its proposed visual.
