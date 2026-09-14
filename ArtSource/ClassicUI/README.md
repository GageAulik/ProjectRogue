# Classical blessing interface

Original externally generated raster artwork for the Greek underworld game. The design uses thin aged-bronze meander rails, restrained laurel engraving and an amber hover state. Black interiors leave a clear reading surface; deity identities live in the power icons and school labels.

| Source | Runtime asset | Purpose |
| --- | --- | --- |
| BlessingNeutral.png | /Game/Art/ClassicUI/T_BlessingNeutral | Complete unselected card and integrated diamond |
| BlessingHover.png | /Game/Art/ClassicUI/T_BlessingHover | Complete amber selected/hover card |
| BlessingHeader.png | /Game/Art/ClassicUI/T_BlessingHeader | Shared laurel title and subtitle plaque |

The built-in image generator produced these using reference-guided editing. [Provenance.json](Provenance.json) records the exact final prompts, input references and output filenames. Source PNGs are copied unchanged, then imported whole with Scripts/import_classic_ui.py. No offline pixel edits, resizing or atlas cutting are used. The cards retain uniform aspect ratio; the header only omits measured exterior black padding at draw time, preserving the complete illustration. A black modal backdrop matches their black exterior.

The imported power icons are clipped into the diamond geometry at runtime. Text, selection input and authoritative power values remain live game content. The former ornate god panes and deity ribbons are not used by the blessing screen.
