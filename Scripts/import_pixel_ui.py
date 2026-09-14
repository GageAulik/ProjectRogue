"""Import staged, re-authored pixel UI through Unreal; integration owner runs."""
from pathlib import Path
import hashlib,json
import unreal

root=Path(unreal.Paths.project_dir())
manifest=json.loads((root/'ArtSource/PixelOverhaul/UI/ImportManifest.json').read_text(encoding='utf-8'))
records=manifest['textures']
for r in records:
    source=root/r['source']
    assert hashlib.sha256(source.read_bytes()).hexdigest()==r['source_sha256'],r['name']
for r in records:
    destination,name=r['asset'].rsplit('/',1)
    task=unreal.AssetImportTask()
    task.filename=str(root/r['source']);task.destination_path=destination;task.destination_name=name
    task.automated=task.save=task.replace_existing=True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture=unreal.load_asset(r['asset']);assert isinstance(texture,unreal.Texture2D),r['asset']
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
        srgb=True,never_stream=True,address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(key,value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
(root/'Saved/PixelUIImport.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
unreal.log('PIXEL UI IMPORT COMPLETE: '+str(len(records)))
