# Ashen Dunes source artwork

The four `*-Generated.png` files are unchanged original outputs from the built-in image generator. Full prompts are beside each source. The roster source includes nine used enemies and an initial Talos concept; the separate four-pose Talos sheet supplies the final boss presentation.

Production crops and foot anchors are measured in `RogueDunesArt.h`. Equal grid slicing is deliberately avoided for the roster and props: the giant scorpion crosses its nominal cell boundary. Talos alone uses four equal animation cells with a shared canvas and foot line.

The importer creates four shared textures, two sprite parent materials, sixteen named material instances and one ground material. Textures use nearest sampling and no mipmaps. Material sample centers enforce a maximum dimension of 48 pixels for ordinary enemies, 64 for elites and props, 80 for Talos, and 64 per ground tile. The other dimension follows the source aspect ratio. Opaque sprite samples reject source alpha below 0.55 to remove generated matte fringes; this does not edit source pixels.

All sprites receive the established bounded local lighting. Actors retain their foot-anchored contact shadows; scenery uses measured alpha shadows. Talos changes articulated idle, walking, anticipation and impact poses rather than rotating a single image. Its foot line remains fixed across poses.

Import: `Scripts/import_dunes_art.py`. Import evidence: `Saved/DunesArtImport.json`. Gameplay-size review: `Saved/Validation/AshenDunes/`, with the final result recorded in `Docs/AshenDunes.md`.
