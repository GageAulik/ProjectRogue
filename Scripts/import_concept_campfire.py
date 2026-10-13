"""Import the approved concept's versioned log base and flame loop only.

This commandlet never loads or saves a map or replaces an existing package.
Saved prop registration is retained; runtime material overrides use these assets.
"""
from pathlib import Path
import hashlib
import json
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT / 'ArtSource/Campfire-ConceptV8-20261013'
DEST = '/Game/Art/Campfire20261013'
MANIFEST = json.loads((ART / 'Animation.json').read_text(encoding='utf-8'))
OUT = ROOT / 'Saved/Validation/Campfire-ConceptV8-20261013'
OUT.mkdir(parents=True, exist_ok=True)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

protected = set((ROOT / 'Content').rglob('*.umap'))
for folder in ['LobbyRestart', 'Characters20261012', 'UIOverhaul20261013']:
    protected.update((ROOT / 'Content/Art' / folder).rglob('*.uasset'))
before = {str(path): sha(path) for path in sorted(protected)}
(OUT / 'Import-ProtectedBefore.json').write_text(json.dumps(before, indent=2) + '\n')
results = []
for filename, name in [('Log-Base-Source.png', 'T_LogBase'), ('Flame-Loop-Source.png', 'T_FlameLoop')]:
    source = ART / filename
    expected = MANIFEST['sources'][filename]
    assert sha(source) == expected['sha256'], 'Generated source has changed.'
    assert not unreal.EditorAssetLibrary.does_asset_exist(DEST + '/' + name), 'Versioned asset already exists.'
    task = unreal.AssetImportTask()
    for field, value in dict(filename=str(source), destination_path=DEST,
                            destination_name=name, automated=True,
                            replace_existing=False, save=True).items():
        task.set_editor_property(field, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(DEST + '/' + name)
    assert texture, 'Concept campfire texture did not import.'
    for field, value in dict(filter=unreal.TextureFilter.TF_NEAREST,
        mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, srgb=True,
        never_stream=True, address_x=unreal.TextureAddress.TA_CLAMP,
        address_y=unreal.TextureAddress.TA_CLAMP).items():
        texture.set_editor_property(field, value)
    assert [texture.blueprint_get_size_x(), texture.blueprint_get_size_y()] == expected['canvas']
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    assert sha(source) == expected['sha256']
    results.append(dict(texture=texture.get_path_name(), source=filename,
        sha256=expected['sha256'], canvas=expected['canvas'], nearest=True, no_mipmaps=True))

differences = [path for path, digest in before.items() if sha(Path(path)) != digest]
assert not differences, 'Protected map or existing art package changed: ' + str(differences)
(OUT / 'Import.json').write_text(json.dumps(dict(passed=True,
    textures=results, protected_assets=len(before), differences=differences,
    frame_count=MANIFEST['frame_count'], frames_per_second=MANIFEST['frames_per_second'],
    map_loaded_or_saved=False), indent=2) + '\n')
unreal.log('CONCEPT_CAMPFIRE_IMPORTED: log base and eight-pose flame; existing art and maps unchanged.')
