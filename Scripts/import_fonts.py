"""Import original licensed typefaces as inline runtime font faces."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
dest = '/Game/Art/Fonts'
unreal.EditorAssetLibrary.make_directory(dest)
records = []
for name, filename in [('FF_Cinzel', 'Cinzel-Variable.ttf'),
                       ('FF_CrimsonText', 'CrimsonText-SemiBold.ttf')]:
    task = unreal.AssetImportTask()
    task.filename = str(root / 'ArtSource' / 'Fonts' / filename)
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    factory = unreal.FontFileImportFactory()
    factory.set_editor_property('batch_create_font_asset', unreal.BatchCreateFontAsset.NO)
    task.factory = factory
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    face = unreal.load_asset(f'{dest}/{name}')
    assert isinstance(face, unreal.FontFace), f'Missing font face: {name}'
    face.set_editor_property('loading_policy', unreal.FontLoadingPolicy.INLINE)
    face.set_editor_property('hinting', unreal.FontHinting.AUTO_LIGHT)
    unreal.EditorAssetLibrary.save_loaded_asset(face)
    records.append({'source': filename, 'asset': face.get_path_name(), 'loading': 'Inline'})
(root / 'Saved' / 'FontImportReport.json').write_text(json.dumps(records, indent=2))
unreal.log('ROGUE_FONTS_IMPORTED: ' + str(len(records)))
