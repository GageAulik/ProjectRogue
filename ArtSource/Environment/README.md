# Approved production environment family

Created September 12, 2026 from the user's approved original oblique arch and
paving. Paint style: dimensional Greek underworld stonework, aged bronze and ivy,
50-degree downward orthographic camera at -45 yaw. Existing character, enemy,
summon and UI assets are retained.

Original generated sheets and complete prompts are preserved alongside derived
game atlases. `Scripts/prepare_environment_art.py` performs the user-authorized
bright-neutral fake-checkerboard cleanup, isolates full silhouettes, retains
original RGB paint, and packs padded atlas regions. It generates
`AssetMetadata.json`, review images on a dark matte, and the runtime measured UV
table. Object aspect ratios are preserved by `RogueEnvironmentArt::Configure`.
Ground surfaces are direct quadrant extractions; Paving is the approved preview
floor. No user reference-game screenshot is used as an imported asset.

- Architecture: arch, column, broken column, stele; tomb, amphora, bench, rubble;
  wall, stairs, statue, brazier; candles, balustrade, plinth, offering bowl.
- Nature: olive tree, cypress, dead tree, roots; boulder, rock pair, shrub, grass;
  riverbank, reeds, left/right foreground branches; ivy, canopy, stones, flowers.
- Stations: portal frame, armory, shrine, forge; archive, offering table, chest,
  blood-oath altar.
- Ground: Paving, Court, Earth, Path and Riverbed.

`Scripts/import_environment_art.py` imports these to `/Game/Art/Environment`
and authors depth-tested translucent sprites, world-aligned ground, feathered
ground overlays, flowing water, and a thin analytic site marker. Ground repeats
use a 384-unit period dividing the 1536-unit chunk
size so origin shifts preserve texture phase. Fire and portal animation layers
retain the established environment flipbook and are grounded to the new bowls
and portal opening.

The large approved arch remains sourced from ArtPreview and uses its measured
two-foot ground anchor. Source metadata and import reports retain SHA256 hashes.

## Revision02 cleanup

The current production atlases include the perspective and foliage corrections
documented in `Revision02/README.md`. Run the revision pipeline after any use of
the original `prepare_environment_art.py`; importing only the original outputs
would replace the approved corrections. The revision changes eight station and
eight architecture cells, and cleans seven tree/brush cells. Dedicated lobby
parallax is deferred, while ordinary grounded scenery still fades over the player.
