"""Import the complete replacement heading; preserve generated RGBA pixels."""
from pathlib import Path
import hashlib
import json
import struct
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
source = root / 'ArtSource/UIPolish-20261012/MenuBanner.png'
expected = '8254b1540447a75e4e796910da408de24681199a86ab3d3862ef6387b3ca9a81'
assert hashlib.sha256(source.read_bytes()).hexdigest() == expected
assert struct.unpack('>II', source.read_bytes()[16:24]) == (2172, 724)
assert source.read_bytes()[25] == 6, 'RGBA source required'
destination = '/Game/Art/UIPolish'
unreal.EditorAssetLibrary.make_directory(destination)
task = unreal.AssetImportTask()
task.filename = str(source)
task.destination_path = destination
task.destination_name = 'T_MenuBanner'
task.automated = True
task.save = True
task.replace_existing = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = unreal.load_asset(destination + '/T_MenuBanner')
assert isinstance(texture, unreal.Texture2D)
for name, value in {
    'filter': unreal.TextureFilter.TF_NEAREST,
    'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
    'srgb': True, 'never_stream': True,
    'address_x': unreal.TextureAddress.TA_CLAMP,
    'address_y': unreal.TextureAddress.TA_CLAMP,
}.items():
    texture.set_editor_property(name, value)
assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
assert hashlib.sha256(source.read_bytes()).hexdigest() == expected
(root / 'Saved/UIPolishBannerImport.json').write_text(json.dumps({
    'source': str(source), 'sha256': expected, 'asset': texture.get_path_name(),
    'dimensions': [2172, 724], 'silhouette_sample': [12, 148, 2148, 376],
    'processing': 'Unmodified generated RGBA; complete silhouette drawn in one sample; nearest filtering, no mipmaps.',
}, indent=2) + '\n', encoding='utf-8')
unreal.log('ROGUE_UI_POLISH_BANNER_IMPORTED')
