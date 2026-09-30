"""Import original mastery artwork unchanged with crisp sampling."""
from pathlib import Path
import hashlib, json, unreal

root = Path(unreal.Paths.project_dir()).resolve()
destination = '/Game/Art/Mastery'
tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(destination)
report = {}
for name in ('MasteryIcons', 'QuestBoardBackground'):
    source = root / 'ArtSource' / 'Mastery' / (name + '.png')
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = 'T_' + name
    task.automated = True
    task.save = True
    task.replace_existing = True
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(destination + '/T_' + name)
    assert texture
    for key, value in {
        'filter': unreal.TextureFilter.TF_NEAREST,
        'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        'srgb': True, 'never_stream': True,
        'address_x': unreal.TextureAddress.TA_CLAMP,
        'address_y': unreal.TextureAddress.TA_CLAMP,
    }.items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
    report[name] = {'sha256': digest, 'source_unchanged': True, 'asset': texture.get_path_name()}
(root / 'Saved' / 'MasteryImport.json').write_text(json.dumps(report, indent=2))
unreal.log('MASTERY IMPORT COMPLETE')
