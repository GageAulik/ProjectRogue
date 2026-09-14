"""Import complete original blessing-card artwork; no offline pixel processing."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
destination = '/Game/Art/ClassicUI'
unreal.EditorAssetLibrary.make_directory(destination)
records = []
for name in ('BlessingNeutral', 'BlessingHover', 'BlessingHeader'):
    task = unreal.AssetImportTask()
    task.filename = str(root / 'ArtSource' / 'ClassicUI' / f'{name}.png')
    task.destination_path = destination
    task.destination_name = f'T_{name}'
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(f'{destination}/T_{name}')
    assert isinstance(texture, unreal.Texture2D), f'Missing artwork: {name}'
    texture.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    texture.set_editor_property('srgb', True)
    texture.set_editor_property('never_stream', True)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    records.append({'source': task.filename, 'asset': texture.get_path_name(), 'processing': 'whole original PNG'})
(root / 'Saved' / 'ClassicUIImportReport.json').write_text(json.dumps(records, indent=2), encoding='utf-8')
unreal.log('ROGUE_CLASSIC_UI_IMPORTED: ' + str(len(records)))
