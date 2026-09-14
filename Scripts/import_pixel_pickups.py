from pathlib import Path
import hashlib,json,unreal
root=Path(unreal.Paths.project_dir()).resolve()
entry=json.loads((root/'ArtSource/PixelOverhaul/Pickups/Manifest.json').read_text())
source=root/entry['source'];assert hashlib.sha256(source.read_bytes()).hexdigest()==entry['sha256']
folder,name=entry['asset'].rsplit('/',1)
task=unreal.AssetImportTask()
for k,v in dict(filename=str(source),destination_path=folder,destination_name=name,automated=True,save=True,replace_existing=True).items():task.set_editor_property(k,v)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture=unreal.load_asset(entry['asset']);assert texture
for k,v in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
        address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():texture.set_editor_property(k,v)
assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
(root/'Saved/PixelPickupsImport.json').write_text(json.dumps(entry,indent=2))
unreal.log('PIXEL PICKUPS IMPORT COMPLETE')
