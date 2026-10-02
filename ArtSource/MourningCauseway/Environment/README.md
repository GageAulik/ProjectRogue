# Causeway environment refinement

`CausewayStone.png` is the unchanged output of the built-in image-generation
tool. Its complete prompt is retained alongside it. It supplies quiet limestone
instead of the former repeating gold court ornament. Runtime sampling uses a
64×64 grid, nearest filtering, mirror addressing and no mipmaps; the source
resolution is not the game's visible pixel budget.

`Scripts/import_causeway_environment.py` creates only Causeway assets under
`Content/Art/MourningCauseway/Environment`. It retains the native cube mesh in
that always-cooked directory, imports the stone source, and creates four materials:

- Stone: world-aligned coarse floor sampling and restrained patch values.
- Masonry: matching coarse stone on top and vertical faces, with directional values.
- Water: reused Riverbed texture, slow quantized jade currents and dark depth bands.
- Mist: sparse world-aligned veils below the deck, with no particle actors.

`RogueCausewayArchitecture.h` derives complete boundary runs and floor pieces
from the unchanged logical floor. `RogueArenaCauseway.cpp` builds instanced
walls, caps, joined posts, slabs, piers, spandrels and arch ribs. Shadows and
face values are presentation only; none of these pieces adds collision.

World-origin offsets are applied at creation and manual rebasing. Shared
Shores/Dunes textures and material parents are not modified. The import writes
its source checksum and material list to the validation directory.
