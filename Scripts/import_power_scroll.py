"""Import the original Power Scroll unchanged with crisp alpha sampling."""
from pathlib import Path
import hashlib, json, unreal
root=Path(unreal.Paths.project_dir()).resolve()
source=root/'ArtSource/PowerScroll/PowerScroll.png'
digest=hashlib.sha256(source.read_bytes()).hexdigest()
destination='/Game/Art/PowerScroll'
unreal.EditorAssetLibrary.make_directory(destination)
task=unreal.AssetImportTask()
task.filename=str(source)
task.destination_path=destination
task.destination_name='T_PowerScroll'
task.automated=task.save=task.replace_existing=True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture=unreal.load_asset(destination+'/T_PowerScroll')
assert texture
for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,srgb=True,never_stream=True,
    address_x=unreal.TextureAddress.TA_CLAMP,address_y=unreal.TextureAddress.TA_CLAMP).items():
    texture.set_editor_property(key,value)
assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
(root/'Saved/PowerScrollImport.json').write_text(json.dumps(dict(source=str(source),sha256=digest,texture=texture.get_path_name(),crop=[285,192,722,906]),indent=2))
unreal.log('POWER SCROLL IMPORT COMPLETE')
