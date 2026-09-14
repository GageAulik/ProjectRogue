"""Import licensed combat audio and the original whole fracture sheet."""
from pathlib import Path
import json, hashlib
import unreal

root=Path(unreal.Paths.project_dir())
audio=root/'AudioSource/Combat'
recipes=json.loads((audio/'processed.json').read_text())['recipes']
report=[]
for recipe in recipes:
    source=audio/recipe['file']
    assert hashlib.sha256(source.read_bytes()).hexdigest()==recipe['sha256']
    task=unreal.AssetImportTask()
    task.filename=str(source)
    task.destination_path='/Game/Audio/Combat'
    task.destination_name=recipe['name']
    task.automated=task.save=task.replace_existing=True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    wave=unreal.load_asset(recipe['asset'])
    assert isinstance(wave,unreal.SoundWave),recipe['asset']
    wave.set_editor_property('sound_group',unreal.SoundGroup.SOUNDGROUP_EFFECTS)
    wave.set_editor_property('looping',False)
    wave.set_editor_property('loading_behavior',unreal.SoundWaveLoadingBehavior.FORCE_INLINE)
    wave.set_editor_property('compression_quality',80)
    unreal.EditorAssetLibrary.save_loaded_asset(wave)
    report.append(dict(asset=recipe['asset'],duration=wave.get_editor_property('duration'),source_sha256=recipe['sha256']))

source=root/'ArtSource/Unbound/EarthsplitterCracks.png'
before=hashlib.sha256(source.read_bytes()).hexdigest()
task=unreal.AssetImportTask()
task.filename=str(source)
task.destination_path='/Game/Art/Unbound'
task.destination_name='T_EarthsplitterCracks'
task.automated=task.save=task.replace_existing=True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture=unreal.load_asset('/Game/Art/Unbound/T_EarthsplitterCracks')
assert texture
for key,value in dict(filter=unreal.TextureFilter.TF_NEAREST,
                     mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                     compression_settings=unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
                     srgb=True,never_stream=True,address_x=unreal.TextureAddress.TA_CLAMP,
                     address_y=unreal.TextureAddress.TA_CLAMP).items():
    texture.set_editor_property(key,value)
unreal.EditorAssetLibrary.save_loaded_asset(texture)
assert hashlib.sha256(source.read_bytes()).hexdigest()==before
(root/'Saved/EchoesAssetImport.json').write_text(json.dumps(dict(audio=report,texture='/Game/Art/Unbound/T_EarthsplitterCracks',texture_source_sha256=before),indent=2))
unreal.log(f'ROGUE ECHOES IMPORT COMPLETE: {len(report)} licensed samples and original fracture sheet')
