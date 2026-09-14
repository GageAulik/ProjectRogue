"""Import the untouched, original six-weapon RGBA sheet for UI and world sprites."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
task = unreal.AssetImportTask()
task.filename = str(root / 'ArtSource' / 'RogueRelics.png')
task.destination_path = '/Game/Art'
task.destination_name = 'T_RogueRelics'
task.automated = True
task.save = True
task.replace_existing = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = unreal.load_asset('/Game/Art/T_RogueRelics')
assert texture, 'Relic artwork import failed'
texture.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
texture.set_editor_property('srgb', True)
texture.set_editor_property('never_stream', True)
texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
unreal.EditorAssetLibrary.save_loaded_asset(texture)
unreal.log('ROGUE RELIC ART IMPORTED: six distinct icons, original whole RGBA sheet')
