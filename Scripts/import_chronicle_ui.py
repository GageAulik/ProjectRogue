"""Import the original whole RGBA atlas; source pixels and alpha stay unchanged."""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir())
source = root / 'ArtSource/ChronicleUI/ChronicleMeters.png'
digest = hashlib.sha256(source.read_bytes()).hexdigest()
destination = '/Game/Art/ChronicleUI'
unreal.EditorAssetLibrary.make_directory(destination)
task = unreal.AssetImportTask()
task.filename = str(source)
task.destination_path = destination
task.destination_name = 'T_ChronicleMeters'
task.automated = True
task.save = True
task.replace_existing = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = unreal.load_asset(destination + '/T_ChronicleMeters')
assert texture, 'Missing Chronicle meter import'
for property_name, value in {
    'filter': unreal.TextureFilter.TF_NEAREST,
    'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
    'srgb': True, 'never_stream': True,
    'address_x': unreal.TextureAddress.TA_CLAMP,
    'address_y': unreal.TextureAddress.TA_CLAMP,
}.items():
    texture.set_editor_property(property_name, value)
unreal.EditorAssetLibrary.save_loaded_asset(texture)
assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
(root / 'Saved/ChronicleArtImport.json').write_text(json.dumps({
    'source': str(source), 'sha256': digest, 'asset': destination + '/T_ChronicleMeters',
    'processing': 'None: full original RGBA source, native transparent background preserved',
}, indent=2))
unreal.log('CHRONICLE UI ART IMPORTED')
