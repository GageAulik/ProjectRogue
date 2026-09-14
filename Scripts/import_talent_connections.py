"""Import whole original talent-connector art without altering source pixels."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
task = unreal.AssetImportTask()
task.filename = str(root / 'ArtSource/TalentUI/TalentConnections.png')
task.destination_path = '/Game/Art/TalentUI'
task.destination_name = 'T_TalentConnections'
task.automated = task.save = task.replace_existing = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
tex = unreal.load_asset('/Game/Art/TalentUI/T_TalentConnections')
assert isinstance(tex, unreal.Texture2D)
tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
tex.set_editor_property('srgb', True)
tex.set_editor_property('never_stream', True)
tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
unreal.EditorAssetLibrary.save_loaded_asset(tex)
unreal.log('ROGUE_TALENT_CONNECTIONS_IMPORTED')
