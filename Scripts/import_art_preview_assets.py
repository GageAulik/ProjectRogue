"""Unreal import for the isolated painted art court. Production assets untouched."""
from pathlib import Path
import hashlib, json, struct
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
folder = root / 'ArtSource/ArtPreview'
destination = '/Game/Art/ArtPreview'
reports = []
for name in ('ObliqueFloor', 'ObliqueArch', 'SpiritWings', 'KeianaStudy', 'HopliteStudy'):
    source = folder / (f'{name}_Isolated.png' if name in ('KeianaStudy', 'HopliteStudy') else f'{name}.png')
    data = source.read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    width, height = struct.unpack('>II', data[16:24])
    if name != 'ObliqueFloor':
        assert data[25] == 6, f'{name} requires genuine RGBA transparency'
    digest = hashlib.sha256(data).hexdigest()
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = f'T_{name}'
    task.automated = task.save = task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(f'{destination}/T_{name}')
    assert texture
    for key,value in dict(filter=unreal.TextureFilter.TF_BILINEAR,
                         mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                         compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
                         srgb=True, never_stream=True,
                         address_x=unreal.TextureAddress.TA_MIRROR if name=='ObliqueFloor' else unreal.TextureAddress.TA_CLAMP,
                         address_y=unreal.TextureAddress.TA_MIRROR if name=='ObliqueFloor' else unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
    reports.append(dict(asset=f'{destination}/T_{name}', size=[width,height], source_sha256=digest))
(root/'Saved/ArtPreviewAssetImport.json').write_text(json.dumps(reports,indent=2),encoding='utf-8')
exec(compile((root/'Scripts/import_art_preview_character_profiles.py').read_text(),
             'import_art_preview_character_profiles.py','exec'))
exec(compile((root/'Scripts/build_art_preview_shadow.py').read_text(),
             'build_art_preview_shadow.py','exec'))
exec(compile((root/'Scripts/build_art_preview_arch.py').read_text(),
             'build_art_preview_arch.py','exec'))
unreal.log('ROGUE ART PREVIEW IMPORT COMPLETE: 5 isolated textures and 2 measured character studies')
