"""Import original generated atlases unchanged; UV selection happens at runtime."""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir())
destination = '/Game/Art/Pursuit'
unreal.EditorAssetLibrary.make_directory(destination)
records = []
for name in ('ExperienceCrystals', 'CombatAccents'):
    source = root / 'ArtSource/Pursuit' / (name + '.png')
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = 'T_' + name
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(destination + '/T_' + name)
    assert texture, name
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
    records.append({'source': str(source), 'sha256': digest, 'asset': destination + '/T_' + name})
(root / 'Saved/PursuitArtImport.json').write_text(json.dumps(records, indent=2))
unreal.log('PURSUIT ART IMPORTED: original RGBA and native alpha preserved')
