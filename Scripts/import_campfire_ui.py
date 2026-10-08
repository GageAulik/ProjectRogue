"""Import original CampfireUI animation with its documented coarse RGBA sampling."""
from pathlib import Path
import hashlib
import json
import struct
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT / 'ArtSource/CampfireUI'
manifest = json.loads((ART / 'Campfire-Manifest.json').read_text(encoding='utf-8'))
source = ART / manifest['production_source']
generated = ART / manifest['source']
assert hashlib.sha256(generated.read_bytes()).hexdigest() == manifest['source_sha256'], 'Generated original changed.'
digest = hashlib.sha256(source.read_bytes()).hexdigest()
assert digest == manifest['production_sha256'], 'Production derivative must match its sampling manifest.'
header = source.read_bytes()[:33]
assert header[:8] == bytes((137,80,78,71,13,10,26,10)), 'Campfire source must be PNG.'
assert list(struct.unpack('>II', header[16:24])) == manifest['production_dimensions'] == [256,128]
assert header[25] == 6, 'Campfire PNG must retain RGBA alpha.'
assert manifest['frame_count'] == 8 and manifest['frame_dimensions'] == [64,64]

destination = '/Game/Art/CampfireUI'
unreal.EditorAssetLibrary.make_directory(destination)
task = unreal.AssetImportTask()
task.filename = str(source)
task.destination_path = destination
task.destination_name = 'T_Campfire'
task.automated = True
task.save = True
task.replace_existing = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = unreal.load_asset(manifest['asset'])
assert texture, 'Missing original CampfireUI texture import.'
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
assert hashlib.sha256(source.read_bytes()).hexdigest() == digest, 'Importer must not modify its source.'
assert hashlib.sha256(generated.read_bytes()).hexdigest() == manifest['source_sha256'], 'Importer must not modify the generated original.'
(ROOT / 'Saved/CampfireUIArtImport.json').write_text(json.dumps({
    'source': str(source), 'source_sha256': digest, 'asset': manifest['asset'],
    'sampling_manifest': str(ART / 'Campfire-Manifest.json'),
    'frame_count': 8, 'frame_dimensions': [64,64], 'frames_per_second': 8,
    'processing': 'Full coarse production RGBA sheet, nearest sampling, no mipmaps, preserved alpha.',
    'status': 'Imported; actual-menu rendering still required for visual acceptance.',
}, indent=2) + '\n', encoding='utf-8')
unreal.log('CAMPFIRE UI IMPORT COMPLETE: original eight-frame bonfire, native 64-pixel frame grid, preserved alpha.')
