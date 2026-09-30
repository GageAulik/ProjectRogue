# Scarcity artwork

Original equipment and Ambrosial Spring artwork was generated with the built-in
image-generation tool. All source PNGs and full generation prompts are preserved
unchanged. `EquipmentIcons.png` is the rejected fine-detail study;
`EquipmentIcons-Pixel.png` is the simplified production source.

The equipment order is four rows: Fallen Hoplite, Hecate, Atalanta, Keiana.
Stable IDs and art indexes follow the `RogueScarcityItems` catalog. Do not derive
UVs from an equal 4×4 grid: the sword and wolf cuirass extend slightly across its
bottom-row boundary. `RogueScarcityItemArt.h` supplies sixteen measured square
crops that preserve each complete silhouette and exclude all neighboring art.

UI and world gear use the same 32×32 effective sample grid and 0.76 centered fit.
Materials discard alpha at or below 0.08, preserving the source while suppressing
faint fringe. Measured regions have at least four source pixels of padding and
at least 12% clear display padding. Square crops preserve aspect ratio; diamond
frames must also retain their own fitted bounds. Imports use nearest filtering,
no mipmaps and real source alpha. Shader fallback must not show the detailed
source directly.

The Spring's crop is `(266,305)` with extent `(724,790)` on its 1254×1254 source,
using foot anchor `(0.495,0.965)`. Its world presentation is 150 units high,
aspect-correct, and sampled at 64×64 with fit 1. `LightingReceive=1` enables the
same scenery lighting response as surrounding props; the existing silhouette
ground shadow anchors it to the floor.

The menu header, choice cards and off-screen Spring marker use the dedicated
`/Game/Art/Scarcity/M_UISpringPixel64` material. `ARogueHUD::SpringIcon` centers
the 724:790 crop inside the supplied bounds while preserving aspect ratio.
The UI material samples at 64×64, rejects alpha at or below 0.08, and uses the
same linear-to-sRGB Canvas output transfer as the existing icon sampler. There
is no full-resolution fallback while shaders load.

`ArtMeasurements.json` preserves baseline equal-cell/0.88-fit findings separately
from the corrected `measured_crop_revision`. The latter records exact crops,
source hash, source and display padding, and 32/48/64-pixel sampler bounds. Static
checks passed for source preservation, complete silhouettes, no crop overlap and
no neighboring alpha above the material cutoff. **Runtime visual review passed:**
the Shipping package was captured at 1600×900 and 1920×1080, with all sixteen
icons compared against the existing Host helms at identical display size and
reviewed in UI and ground contexts. Each twelve-scene run passed 105 assertions;
the captures were also visually inspected. Source dimensions and numerical
checks alone were not used to approve the art. Capture paths and review limits
are recorded in the milestone.

See `Docs/ArtDirection.md` and `Docs/ScarcityMilestone.md` for acceptance rules and
captured results. Full generation prompts are stored beside the originals. No
external copyrighted artwork is included.
