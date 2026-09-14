"""Import original Gear UI PNGs whole; run only in the Unreal Editor Python context.

The source art is never modified. Runtime consumers use measured square UVs from
ArtSource/GearUI/regions.json, since generated subjects are not quarter-cell aligned.
"""
from pathlib import Path
import hashlib
import json
import unreal


root = Path(unreal.Paths.project_dir())
source_dir = root / 'ArtSource' / 'GearUI'
destination = '/Game/Art/GearUI'
names = ('EquipmentExpansion', 'EquipmentInterface')
unreal.EditorAssetLibrary.make_directory(destination)
imported = []
for name in names:
    source = source_dir / f'{name}.png'
    assert source.is_file(), f'Missing original gear artwork: {source}'
    original_hash = hashlib.sha256(source.read_bytes()).hexdigest()
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = f'T_{name}'
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset_path = f'{destination}/T_{name}'
    texture = unreal.load_asset(asset_path)
    assert texture, f'Gear artwork import failed: {name}'
    texture.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    texture.set_editor_property('srgb', True)
    texture.set_editor_property('never_stream', True)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert hashlib.sha256(source.read_bytes()).hexdigest() == original_hash, 'Original artwork changed during import'
    imported.append({'asset': asset_path, 'source': str(source), 'sha256': original_hash})

report = root / 'Saved' / 'GearUIImportReport.json'
report.parent.mkdir(parents=True, exist_ok=True)
report.write_text(json.dumps({'textures': imported, 'source_processing': 'None; original whole RGBA images',
                              'sampling': 'Nearest, no mipmaps, never stream, clamp edges, uncompressed RGBA'}, indent=2))
unreal.log(f'ROGUE GEAR UI IMPORTED: {len(imported)} whole textures')
