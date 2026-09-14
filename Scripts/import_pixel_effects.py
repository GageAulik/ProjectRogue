"""Import prepared pixel effect sheets into their stable production texture IDs."""
from pathlib import Path
import hashlib,json,unreal
root=Path(unreal.Paths.project_dir()).resolve()
manifest=json.loads((root/'ArtSource/PixelOverhaul/Effects/Manifest.json').read_text())
reports=[]
for entry in manifest['textures']:
    source=root/entry['prepared'];assert hashlib.sha256(source.read_bytes()).hexdigest()==entry['prepared_sha256']
    destination,name=entry['asset'].rsplit('/',1)
    task=unreal.AssetImportTask();task.filename=str(source);task.destination_path=destination;task.destination_name=name
    task.automated=task.save=task.replace_existing=True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture=unreal.load_asset(entry['asset']);assert texture,entry['asset']
    for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
        address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():texture.set_editor_property(key,value)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    reports.append(dict(asset=entry['asset'],prepared_sha256=entry['prepared_sha256'],status='imported'))
(root/'Saved/PixelEffectsImport.json').write_text(json.dumps(reports,indent=2))
unreal.log('PIXEL EFFECTS IMPORT COMPLETE '+str(len(reports)))
