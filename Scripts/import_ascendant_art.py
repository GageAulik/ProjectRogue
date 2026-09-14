"""Import the two original unique-equipment images without changing source pixels."""
from pathlib import Path
from datetime import datetime, timezone
import ast
import hashlib
import json
import struct
import zlib
import unreal

root = Path(unreal.Paths.project_dir())
parsed = ast.parse((root / 'Scripts/import_wayfarer_art.py').read_text())
parser = next(n for n in parsed.body if isinstance(n, ast.FunctionDef) and n.name == 'png_info')
exec(compile(ast.Module(body=[parser], type_ignores=[]), 'existing_png_reader', 'exec'))
destination = '/Game/Art/Ascendant'
unreal.EditorAssetLibrary.make_directory(destination)
entries = []
for name in ('Earthsplitter', 'PackwardensBond'):
    source = root / 'ArtSource/Ascendant' / (name + '.png')
    data = source.read_bytes()
    info = png_info(data)
    assert info['native_rgba_alpha'] and info['alpha_min'] == 0 and info['alpha_max'] > 0, name
    source_hash = hashlib.sha256(data).hexdigest()
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = 'T_' + name
    task.automated = task.save = task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    path = destination + '/T_' + name
    texture = unreal.load_asset(path)
    assert texture, path
    for key, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
                           mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                           compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
                           srgb=True, never_stream=True,
                           address_x=unreal.TextureAddress.TA_CLAMP,
                           address_y=unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert hashlib.sha256(source.read_bytes()).hexdigest() == source_hash
    entries.append(dict(name=name, source=str(source), sha256=source_hash, asset=path, **info))
(root / 'Saved/AscendantArtImport.json').write_text(json.dumps(dict(
    created_utc=datetime.now(timezone.utc).isoformat(), textures=entries,
    source_processing='Original whole PNGs; no cropping, recoloring or alpha reconstruction'), indent=2), encoding='utf-8')
unreal.log('ROGUE ASCENDANT ART: both unique item textures imported with original transparency')
