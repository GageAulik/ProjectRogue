"""Import six original Wayfarer PNGs whole, from the Unreal Editor Python context.

No source pixels are created, converted, split, resized or repaired. Preflight
requires genuine non-opaque RGBA alpha for motion, relics, symbols and effects.
Measured animation/frame metadata is maintained separately by the art owner.
"""
from datetime import datetime, timezone
from pathlib import Path
import hashlib
import json
import struct
import zlib

import unreal


NAMES = ('WolfMotion', 'WolfRelics', 'TalentWolf', 'TreeWolf',
         'WayfarerSymbols', 'WayfarerEffects')
REQUIRE_ALPHA = {'WolfMotion', 'WolfRelics', 'WayfarerSymbols', 'WayfarerEffects'}


def png_info(data):
    """Read dimensions and existing alpha without any image-library dependency."""
    assert data[:8] == b'\x89PNG\r\n\x1a\n', 'Source must be a PNG'
    assert len(data) >= 33 and data[12:16] == b'IHDR', 'Missing PNG header'
    width, height, depth, color, compression, filtering, interlace = struct.unpack('>IIBBBBB', data[16:29])
    assert width > 0 and height > 0 and compression == 0 and filtering == 0, 'Invalid PNG header'
    result = {'width': width, 'height': height, 'bit_depth': depth,
              'png_color_type': color, 'native_rgba_alpha': color == 6,
              'alpha_min': None, 'alpha_max': None, 'fully_transparent_pixels': None}
    if color != 6:
        return result
    assert depth == 8 and interlace == 0, 'RGBA preflight supports original 8-bit non-interlaced PNGs'
    compressed = []
    position = 8
    while position + 12 <= len(data):
        length = struct.unpack('>I', data[position:position + 4])[0]
        kind = data[position + 4:position + 8]
        end = position + 12 + length
        assert end <= len(data), 'Truncated PNG chunk'
        if kind == b'IDAT':
            compressed.append(data[position + 8:position + 8 + length])
        position = end
        if kind == b'IEND':
            break
    pixels = zlib.decompress(b''.join(compressed))
    stride = width * 4
    assert len(pixels) == (stride + 1) * height, 'Unexpected decoded PNG length'
    previous = [0] * width
    minimum, maximum, transparent = 255, 0, 0
    for row in range(height):
        start = row * (stride + 1)
        mode = pixels[start]
        assert mode <= 4, 'Unsupported PNG filter'
        current = []
        left = upper_left = 0
        # RGBA PNG filters operate independently on each byte channel. Reading
        # only alpha reconstructs the original alpha exactly without a raster edit.
        for x in range(width):
            above = previous[x]
            predictor = 0
            if mode == 1:
                predictor = left
            elif mode == 2:
                predictor = above
            elif mode == 3:
                predictor = (left + above) // 2
            elif mode == 4:
                value = left + above - upper_left
                pa, pb, pc = abs(value - left), abs(value - above), abs(value - upper_left)
                predictor = left if pa <= pb and pa <= pc else above if pb <= pc else upper_left
            alpha = (pixels[start + 1 + x * 4 + 3] + predictor) & 255
            current.append(alpha)
            minimum, maximum = min(minimum, alpha), max(maximum, alpha)
            transparent += alpha == 0
            left, upper_left = alpha, above
        previous = current
    result.update(alpha_min=minimum, alpha_max=maximum, fully_transparent_pixels=transparent)
    return result


root = Path(unreal.Paths.project_dir())
source_dir = root / 'ArtSource' / 'Wayfarer'
destination = '/Game/Art/Wayfarer'

# Check all six files before importing any of them. A rejected RGB/checkerboard
# candidate must not partially replace an otherwise valid asset set.
sources = []
for name in NAMES:
    source = source_dir / f'{name}.png'
    assert source.is_file(), f'Missing final original Wayfarer artwork: {source}'
    data = source.read_bytes()
    details = png_info(data)
    if name in REQUIRE_ALPHA:
        assert details['native_rgba_alpha'] and details['alpha_min'] == 0 and details['alpha_max'] > 0, (
            f'{name} requires original visible RGBA artwork with truly transparent pixels; RGB or opaque checkerboard candidates cannot be imported')
    sources.append({'name': name, 'source': str(source), 'sha256': hashlib.sha256(data).hexdigest(), **details})

unreal.EditorAssetLibrary.make_directory(destination)
imported = []
for details in sources:
    name = details['name']
    task = unreal.AssetImportTask()
    task.filename = details['source']
    task.destination_path = destination
    task.destination_name = f'T_{name}'
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset_path = f'{destination}/T_{name}'
    texture = unreal.load_asset(asset_path)
    assert texture, f'Wayfarer artwork import failed: {name}'
    texture.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    texture.set_editor_property('srgb', True)
    texture.set_editor_property('never_stream', True)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert hashlib.sha256(Path(details['source']).read_bytes()).hexdigest() == details['sha256'], 'Original artwork changed during import'
    imported.append({'asset': asset_path, **details})

# Match the existing locked talent technique: desaturate the imported art by
# 88%, retain vertex tint, and multiply texture alpha by vertex alpha.
lib = unreal.MaterialEditingLibrary
material_name = 'M_TalentWolfMuted'
material_path = f'{destination}/{material_name}'
material = unreal.load_asset(material_path) if unreal.EditorAssetLibrary.does_asset_exist(material_path) else None
if material is None:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        material_name, destination, unreal.Material, unreal.MaterialFactoryNew())
assert material, 'Could not create Wolf locked-talent material'
lib.delete_all_material_expressions(material)
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('two_sided', True)
sample = lib.create_material_expression(material, unreal.MaterialExpressionTextureSample, -600, -100)
sample.set_editor_property('texture', unreal.load_asset(f'{destination}/T_TalentWolf'))
desaturate = lib.create_material_expression(material, unreal.MaterialExpressionDesaturation, -350, -100)
amount = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -600, 140)
amount.set_editor_property('r', .88)
vertex = lib.create_material_expression(material, unreal.MaterialExpressionVertexColor, -350, 180)
color = lib.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, -100)
opacity = lib.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, 180)
for source, output, target, input_name in (
        (sample, '', desaturate, ''), (amount, '', desaturate, 'Fraction'),
        (desaturate, '', color, 'A'), (vertex, '', color, 'B'),
        (sample, 'A', opacity, 'A'), (vertex, 'A', opacity, 'B')):
    assert lib.connect_material_expressions(source, output, target, input_name), input_name
assert lib.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY)
lib.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)

report = root / 'Saved' / 'WayfarerArtImport.json'
report.parent.mkdir(parents=True, exist_ok=True)
report.write_text(json.dumps({
    'created_utc': datetime.now(timezone.utc).isoformat(),
    'textures': imported,
    'state_materials': [material_path],
    'source_processing': 'None; original whole PNG bytes retained',
    'sampling': 'Nearest, no mipmaps, sRGB, never stream, clamp edges, vector-displacement RGBA compression',
    'frame_metadata': 'Not generated or modified by this importer',
}, indent=2), encoding='utf-8')
unreal.log(f'ROGUE WAYFARER ART IMPORTED: {len(imported)} whole textures and one muted talent material')
