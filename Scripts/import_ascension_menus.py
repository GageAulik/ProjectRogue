"""Import original pixel menu textures. Run inside Unreal's Python commandlet."""
from pathlib import Path
import hashlib
import json
import unreal

root=Path(unreal.Paths.project_dir())
manifest=json.loads((root/'ArtSource/AscensionMenus/ImportManifest.json').read_text(encoding='utf-8'))
for entry in manifest['textures']:
    source=root/entry['source']
    assert hashlib.sha256(source.read_bytes()).hexdigest()==entry['source_sha256']
    path,name=entry['asset'].rsplit('/',1)
    task=unreal.AssetImportTask()
    task.filename=str(source);task.destination_path=path;task.destination_name=name
    task.automated=task.save=task.replace_existing=True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture=unreal.load_asset(entry['asset'])
    assert isinstance(texture,unreal.Texture2D)
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        srgb=True,never_stream=True,address_x=unreal.TextureAddress.TA_CLAMP,
        address_y=unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(key,value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
(root/'Saved/AscensionMenuArtImport.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
unreal.log('ASCENSION MENU ART IMPORT COMPLETE: '+str(len(manifest['textures'])))
