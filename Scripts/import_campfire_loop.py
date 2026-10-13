"""Import only the approved campfire continuation sheet; never load/save the map.

UnrealEditor-Cmd ProjectRogue.uproject -run=pythonscript
  -script=Scripts/import_campfire_loop.py -unattended -nop4
The existing Flame/Hearth textures, saved prop properties and maps are protected.
"""
from pathlib import Path
import hashlib
import json
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT / 'ArtSource/LobbyRestart/Asymmetric-Layers-20261010/FireAnimation-20261012'
DEST = '/Game/Art/LobbyRestart/AsymmetricV6'
SOURCE = ART / 'Flame-Loop-Source.png'
MANIFEST = json.loads((ART / 'Animation.json').read_text(encoding='utf-8'))

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

assert sha(SOURCE) == MANIFEST['generated_source']['sha256'], 'Generated source has changed.'
protected = list((ROOT / 'Content/Maps').glob('*.umap'))
protected += list((ROOT / 'Content/Art/LobbyRestart/AsymmetricV6').glob('*.uasset'))
protected = [path for path in protected if path.stem != 'T_FlameLoop']
before = {str(path): sha(path) for path in protected}

task = unreal.AssetImportTask()
for name, value in dict(filename=str(SOURCE), destination_path=DEST,
                       destination_name='T_FlameLoop', automated=True,
                       replace_existing=True, save=True).items():
    task.set_editor_property(name, value)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = unreal.load_asset(DEST + '/T_FlameLoop')
assert texture, 'Campfire continuation texture did not import.'
for name, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
    mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
    lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, srgb=True,
    never_stream=True, address_x=unreal.TextureAddress.TA_CLAMP,
    address_y=unreal.TextureAddress.TA_CLAMP).items():
    texture.set_editor_property(name, value)
assert [texture.blueprint_get_size_x(), texture.blueprint_get_size_y()] == MANIFEST['generated_source']['canvas']
assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
assert all(sha(Path(path)) == digest for path, digest in before.items()), 'Protected lobby asset changed.'
assert sha(SOURCE) == MANIFEST['generated_source']['sha256']
out = ROOT / 'Saved/Validation/CampfireLoop-20261012'
out.mkdir(parents=True, exist_ok=True)
(out / 'Import.json').write_text(json.dumps(dict(
    passed=True, texture=texture.get_path_name(), source_sha256=sha(SOURCE),
    frame_count=MANIFEST['frame_count'], frames_per_second=MANIFEST['frames_per_second'],
    protected_assets=len(before), map_loaded_or_saved=False), indent=2) + '\n')
unreal.log('CAMPFIRE_LOOP_IMPORTED: unchanged source, nearest sampling, all existing lobby assets preserved.')
