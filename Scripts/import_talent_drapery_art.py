"""Import only the revised talent backdrop; run inside Unreal Python."""
from pathlib import Path
import hashlib
import json
import struct
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
manifest = json.loads((root / 'ArtSource/AscensionMenus/AdultDraperyImportManifest.json').read_text(encoding='utf-8'))
for name, expected in manifest['provenance']['original_hashes'].items():
    assert hashlib.sha256((root / 'ArtSource/AscensionMenus' / name).read_bytes()).hexdigest() == expected
for entry in manifest['textures']:
    source = root / entry['source']
    assert hashlib.sha256(source.read_bytes()).hexdigest() == entry['source_sha256']
    assert struct.unpack('>II', source.read_bytes()[16:24]) == tuple(entry['presentation_size'])
    path, name = entry['asset'].rsplit('/', 1)
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = path
    task.destination_name = name
    task.automated = task.save = task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(entry['asset'])
    assert isinstance(texture, unreal.Texture2D)
    for key, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
                           mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                           compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
                           srgb=True, never_stream=True,
                           address_x=unreal.TextureAddress.TA_CLAMP,
                           address_y=unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert hashlib.sha256(source.read_bytes()).hexdigest() == entry['source_sha256']
(root / 'Saved/TalentDraperyArtImport.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
unreal.log('TALENT DRAPERY ART IMPORT COMPLETE')
