"""Import the original layered main-menu art with its documented RGBA sampling."""
from pathlib import Path
import hashlib
import json
import struct
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT / 'ArtSource/MainMenu'
manifest = json.loads((ART / 'MainMenu-Manifest.json').read_text(encoding='utf-8'))
assert manifest['native_dimensions'] == [768, 432]
for name, expected in manifest['original_hashes'].items():
    assert hashlib.sha256((ART / name).read_bytes()).hexdigest() == expected, 'Generated original changed: ' + name
destination = '/Game/Art/MainMenu'
unreal.EditorAssetLibrary.make_directory(destination)
tasks = []
for entry in manifest['textures']:
    source = ART / entry['production_source']
    assert hashlib.sha256(source.read_bytes()).hexdigest() == entry['production_sha256']
    header = source.read_bytes()[:33]
    assert header[:8] == bytes((137, 80, 78, 71, 13, 10, 26, 10))
    assert list(struct.unpack('>II', header[16:24])) == entry['native_dimensions'] == [768, 432]
    assert header[25] == 6, 'Production source must retain RGBA alpha.'
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = 'T_MainMenu_' + entry['name']
    task.automated = True
    task.save = True
    task.replace_existing = True
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
settings = {
    'filter': unreal.TextureFilter.TF_NEAREST,
    'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
    'srgb': True,
    'never_stream': True,
    'address_x': unreal.TextureAddress.TA_CLAMP,
    'address_y': unreal.TextureAddress.TA_CLAMP,
}
for entry in manifest['textures']:
    texture = unreal.load_asset(entry['asset'])
    assert texture, 'Missing menu texture: ' + entry['asset']
    for name, value in settings.items():
        texture.set_editor_property(name, value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert texture.get_editor_property('filter') == unreal.TextureFilter.TF_NEAREST
    assert texture.get_editor_property('mip_gen_settings') == unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS
    assert texture.get_editor_property('never_stream') is True
for name, expected in manifest['original_hashes'].items():
    assert hashlib.sha256((ART / name).read_bytes()).hexdigest() == expected, 'Importer modified generated source.'
(ROOT / 'Saved/MainMenuArtImport.json').write_text(json.dumps({
    'assets': [entry['asset'] for entry in manifest['textures']],
    'native_dimensions': [768, 432],
    'sampling_manifest': str(ART / 'MainMenu-Manifest.json'),
    'sources_unchanged': True,
    'settings': 'Nearest sampling, no mipmaps, RGBA vector compression, sRGB, clamp, never stream.',
    'status': 'Imported; actual-menu rendering required for visual acceptance.',
}, indent=2) + '\n', encoding='utf-8')
unreal.log('MAIN MENU ART IMPORT COMPLETE: original red Greek underworld, 6 depth/effect planes, 2 exact-geometry emission planes, 768x432 native RGBA.')
