# Evolution production artwork

These are original sprites generated with the built-in image tool for the
approved Evolution implementation. The complete prompts are stored beside every
source. PNG pixels are preserved unchanged, including the two superseded atlas
revisions. No reference-game artwork is imported.

The production sources are:

| Source | Forms | Authored poses |
| --- | --- | --- |
| DivineSpark-Source.png | Cracked bronze vessel and divine flame | 4 |
| TravelForms-Revision02.png | Spirit bird, rolling boulder, Typhon dragon, phoenix, sea horse, water serpent | 24 |
| SummonForms-Revision02.png | Spectral guardian, reaper, bone ballista, soul skiff, Hades wolf, grave colossus | 24 |
| GrowthForms-Source.png | Hydra vine, walking bloom, ice pillar, lamenting shade | 16 |
| Monolith-Source.png | Upright stone with a cracked amber core | 4 |

The first travel sheet had a clipped upper wing and dragon sprites that touched.
The second travel source separates those silhouettes. The second summon source
reduces diffuse glow and improves weapon separation. Neither revision changes
the original source file. Production sampling removes translucent mist; it does
not repaint or change the opaque subjects.

`ArtMeasurements.json` records hashes, actual source dimensions, measured
silhouette bounds, shared per-form canvases and ground/foot anchors. Source
weapons and roots cross nominal atlas cells, so equal-cell slicing is invalid.
`Scripts/measure_evolution_art.py` reproduces the corresponding C++ data without
writing image pixels. `RogueAscensionArt.h` applies the data to the existing
fixed billboard presentation.

The Divine Spark enforces a 32-pixel longest world canvas axis; other forms
normally enforce 48. Actual-game review found that the long padded attack
canvases of LamentShade and HadesWolf reduced their standing bodies to only
15–21 samples. Those two forms instead retain about 32 occupied samples high:
their canvas grids are 102×34 and 85×34 respectively. Their standing bodies
remain below 48×48; the extra canvas samples cover transparent margins and
extended attack reach, not finer body detail. Aspect is preserved. The UI marker uses 32-by-32 samples and the same
measured aspect. All sprites use nearest sampling, no mipmaps, true alpha,
binary rejection at alpha 0.55, and a measured frame mask that prevents an
expanded shared canvas from borrowing neighboring poses. The world material
reuses the existing scenery lighting receiver. Large world dimensions are not
permission to reveal the original sheet's fine detail.

`Scripts/import_evolution_art.py` imports five unchanged textures and builds
the world material plus Divine Spark icon and yellow-outline marker materials.
The marker's RGB and outline share one coarse alpha sample, so no detailed
fallback or separately filtered halo can appear. The pickup's flame advances
through four poses using the paused run clock. The vessel remains anchored.

`ARogueVFXSystem::SetAscensionPersistent` reuses the existing bounded component
pool. It owns no combat calculation. Its caller supplies the actual position,
heading and normalized animation phase, and releases it using the same key.
Shapes keep a fixed camera-facing plane; only horizontal mirroring changes
left/right facing. No continuously rotating body picture substitutes for an
authored animation. Terrain/rebase, menu pause and effect reduction retain the
renderer lifecycle. Damage remains independent of missing art or pool capacity.

`SamplingPreview.html` and `SamplingReview.png` show all 72 poses through a
browser emulation of the production crop and coarse sampler. They are for source
and sampling inspection, not game captures. The original Keiana reference and
current Dunes budgets remain the pixel-density references. Actual game review
must still inspect every branch, normal and reduced effects, busy encounters,
real target endpoints, both delivery phases and small UI/ground presentations.
Import success, distinct-frame checks and this contact sheet are not visual
approval or evidence that every Evolution branch is integrated.

The completed 0.23.0 actual-game review is recorded in
`Docs/EvolutionArtReview-0.23.0.md` and `Docs/EvolutionUIReview-0.23.0.md`.
`Saved/Validation/EvolutionFinalReview/Review.html` contains all 58 branch clips
and twelve UI images, with a manifest identifying the original capture runs.
The reviews list inspected samples and remaining human-playtest limits.
