# Sanctuary upgrade artwork

`BlessingAltar-Generated.png` is original artwork made using the built-in Image
Generation tool. The complete prompt is `BlessingAltar-Prompt.txt`; the approved
Architecture-Final-Review sheet supplied style and perspective reference only.
The generated source is retained unchanged. User-authorized local background
cleanup and uniform scaling produce `BlessingAltar.png` via
`Scripts/prepare_sanctuary_upgrades.py`; `AssetMetadata.json` records both hashes,
measured UVs and source bounds. `BlessingAltar-Review.png` shows final transparency
against dark stone colors.

`Scripts/import_sanctuary_upgrades.py` imports the altar and authors two original
analytic materials: a descending gold beam with falling motes and a restrained
ground seal. All time terms repeat every eight seconds. The ray is drawn behind
characters and ordinary scenery so its translucent cover preserves the player.
It does not re-enable the deferred parallax layers. The altar uses the normal
grounded sprite, contact-shadow, fire animation and occlusion systems.

`Scripts/import_warning_material.py` authors the separate hostile-warning
material from real attack shape parameters. `import_sanctuary_feature_art.py`
runs both importers in one Unreal editor session. Content assets are under
`/Game/Art/SanctuaryUpgrades` and `/Game/Art/Environment/M_HostileWarning`.
