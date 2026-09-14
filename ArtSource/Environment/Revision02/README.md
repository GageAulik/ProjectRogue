# Perspective and foliage cleanup — September 12, 2026

The approved production camera stays at pitch −50°, yaw −45°. Original artwork
was repainted with the built-in Image Generation tool, using the approved arch
and paving as visual references. Object aspect ratios remain unchanged during
packing; no perspective stretching is applied.

## Generated paint and prompts

- `Stations-Perspective-Generated.png` / `Stations-Perspective-Prompt.txt`:
  eight replacement stations. The final portal and shrine come from the guided
  sheet below.
- `Architecture-Perspective-Generated.png` / `Architecture-Perspective-Prompt.txt`:
  column, broken column, bench, stairs, plinth, tomb, balustrade and stele.
  The final tomb and balustrade come from the guided sheet below.
- `Geometry-Corrected-Generated.png` / `Geometry-Corrected-Prompt.txt`:
  final portal, shrine, tomb and balustrade, painted from the code-native
  `Perspective-Geometry-Guide.png`. `make_perspective_geometry_guide.py`
  constructs that guide using the shared projection, whose ground axes are
  approximately ±37.45° on screen. These are painted assets, so numerical guide
  angles are not a claim that every painted edge is mathematically exact.

The generated sheets contained a baked checker pattern. User-authorized local
Python cleanup removes both exterior background and large enclosed neutral
background islands, including the portal opening. The approved ArtPreview arch
is retained. Original atlases and metadata in this directory are immutable
baseline inputs for reproducing the revision.

## Foliage

`Nature-Clean.png` darkens all white/pale pixels in the olive, cypress, shrub,
two branch, ivy and canopy cells, including interior highlights as explicitly
requested. The other nine cells remain byte-identical. The alpha silhouette is
retained, edge contamination is cleaned, and nearby color is padded into fully
transparent texels to avoid filtering halos.

The pale-pixel selection is `(mean RGB > 130 and channel spread < 90) or
(minimum channel > 110 and maximum channel > 160)`. Selected pixels become dark
earth/foliage tones with mean 72–98 and maximum channel 120. See
`Nature-Edge-Cleanup.json` for measured per-cell results. After-only previews are
`Nature-Tree-Final-00.png`, `Nature-Tree-Final-Zoom-00.png`, and the corresponding
`01` cypress images. Older comparison images intentionally retain the original
on one side and should not be mistaken for final art.

## Reproduction and integration

1. Run `Scripts/clean_environment_foliage.py` with the project art Python runtime
   to regenerate `Nature-Clean.png` and its review/metrics files.
2. Run `Scripts/refine_environment_art.py` to pack the revised station and
   architecture cells, copy cleaned nature without losing transparent RGB
   padding, and regenerate production metadata and `RogueEnvironmentRegions.inl`.
3. Run `Scripts/import_environment_art.py` inside Unreal to update textures and
   materials. Rebuild the editor module when the measured UV table changes.

`RefinementManifest.json`, production `AssetMetadata.json` and
`Saved/EnvironmentAssetImport.json` record source/output hashes. The final review
sheets are `Stations-Final-Review.jpg`, `Architecture-Final-Review.jpg`, and
`Nature-Final-Review.jpg`. In-game checks and their limits are recorded in
`Docs/EnvironmentValidation.md`.
