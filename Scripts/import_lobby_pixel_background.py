"""Apply the approved background repaint without loading or saving a map.

Only T_Background and MI_Background are replaced/saved. Their previous packages
are backed up before import; other lobby assets, maps and characters are hashed.
The source and sampling constants are also used by the full v6 lobby importer.
"""
from pathlib import Path
import datetime
import hashlib
import json
import shutil
import struct

BACKGROUND_SOURCE = 'ArtSource/LobbyRestart/Background-Pixel-20261012/Background-Remade.png'
BACKGROUND_SHA256 = '72e86b66a6e3f6cc0e4c4debd106adffbf34a4647050b78c810f159e5203d875'
BACKGROUND_CANVAS = (1672, 941)
BACKGROUND_GRID = (896, 504)
BACKGROUND_SCALARS = {'Quantize': 1.0, 'FlipX': 0.0}
BACKGROUND_VECTORS = {'NativeGrid': (*BACKGROUND_GRID, 0, 0), 'Crop': (0, 0, 1, 1)}
DEST = '/Game/Art/LobbyRestart/AsymmetricV6'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def approved_background_source(root):
    """Validate the exact reviewed source, without modifying historical v6 data."""
    source = root / BACKGROUND_SOURCE
    assert sha(source) == BACKGROUND_SHA256, 'Approved background source changed.'
    header = source.read_bytes()[:26]
    assert header[:8] == b'\x89PNG\r\n\x1a\n', 'Expected PNG source.'
    assert struct.unpack('>II', header[16:24]) == BACKGROUND_CANVAS
    assert tuple(header[24:26]) == (8, 2), 'Expected original 8-bit RGB canvas.'
    return source


def configure_background_material(unreal, material, texture):
    lib = unreal.MaterialEditingLibrary
    # UE 5.8 setters return false even after assigning; verify actual readback below.
    lib.set_material_instance_texture_parameter_value(material, 'AtlasTexture', texture)
    for name, value in BACKGROUND_SCALARS.items():
        lib.set_material_instance_scalar_parameter_value(material, name, value)
    for name, value in BACKGROUND_VECTORS.items():
        lib.set_material_instance_vector_parameter_value(material, name, unreal.LinearColor(*value))


def material_state(unreal, material):
    lib = unreal.MaterialEditingLibrary
    texture = lib.get_material_instance_texture_parameter_value(material, 'AtlasTexture')
    parent = material.get_editor_property('parent')
    state = {'parent': parent.get_path_name() if parent else None,
             'AtlasTexture': texture.get_path_name() if texture else None}
    for name in BACKGROUND_SCALARS:
        state[name] = lib.get_material_instance_scalar_parameter_value(material, name)
    for name in BACKGROUND_VECTORS:
        color = lib.get_material_instance_vector_parameter_value(material, name)
        state[name] = [color.r, color.g, color.b, color.a]
    return state


def protected_snapshot(root, intended):
    paths = []
    for folder in ('Content/Art/LobbyRestart', 'Content/Maps', 'Content/Art/Characters'):
        paths.extend(path for path in (root / folder).rglob('*') if path.is_file())
    return {str(path.relative_to(root)): sha(path) for path in sorted(paths) if path not in intended}


def main():
    import unreal

    root = Path(unreal.Paths.project_dir()).resolve()
    source = approved_background_source(root)
    art = root / 'ArtSource/LobbyRestart/Asymmetric-Layers-20261010'
    layout_path = art / 'Layout-v6.json'
    layout = json.loads(layout_path.read_text(encoding='utf-8'))
    assert layout['revision'].startswith('v6:')
    assert tuple(layout['canvas']) == BACKGROUND_GRID
    assert sha(art / layout['background']) == layout['background_sha256']
    for row in layout['layers']:
        assert sha(art / row['file']) == row['source_sha256'], row['id']
    source_paths = {source, layout_path, art / layout['background'], art / layout['character']['file']}
    source_paths.update(art / row['file'] for row in layout['layers'])
    source_before = {str(path.relative_to(root)): sha(path) for path in source_paths}

    texture_path = DEST + '/T_Background'
    material_path = DEST + '/MI_Background'
    material = unreal.load_asset(material_path)
    texture = unreal.load_asset(texture_path)
    assert texture and material, 'Existing v6 background assets are required.'
    material_before = material_state(unreal, material)
    assert material_before['parent'] == DEST + '/M_AsymmetricBackground.M_AsymmetricBackground'
    assert material_before['AtlasTexture'] == texture.get_path_name()

    content = root / 'Content/Art/LobbyRestart/AsymmetricV6'
    intended = {content / (name + '.uasset') for name in ('T_Background', 'MI_Background')}
    assert all(path.is_file() for path in intended), 'Both existing asset packages must be present.'
    # These editor packages are self-contained; do not silently overwrite unbacked sidecars.
    for path in intended:
        assert not path.with_suffix('.ubulk').exists() and not path.with_suffix('.uexp').exists()
    before = protected_snapshot(root, intended)
    changed_before = {str(path.relative_to(root)): sha(path) for path in intended}
    out = root / 'Saved/Validation/BackgroundPixel-20261012'
    out.mkdir(parents=True, exist_ok=True)
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S%f')
    backup = out / ('BeforeImport-' + stamp)
    backup.mkdir()
    for path in sorted(intended):
        shutil.copy2(path, backup / path.name)
        assert sha(backup / path.name) == sha(path)
    (backup / 'Baseline.json').write_text(json.dumps(dict(
        intended_assets=changed_before, protected_assets=before, sources=source_before,
        material=material_before), indent=2) + '\n', encoding='utf-8')

    report = dict(passed=False, backup=str(backup), source=str(source),
                  source_sha256=BACKGROUND_SHA256, source_canvas=list(BACKGROUND_CANVAS),
                  map_loaded_or_saved=False, material_before=material_before)
    try:
        task = unreal.AssetImportTask()
        for name, value in dict(filename=str(source), destination_path=DEST,
                               destination_name='T_Background', automated=True,
                               replace_existing=True, save=False).items():
            task.set_editor_property(name, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        texture = unreal.load_asset(texture_path)
        assert texture, 'Approved background did not import.'
        settings = dict(filter=unreal.TextureFilter.TF_NEAREST,
            mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON,
            lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, srgb=True,
            never_stream=True, address_x=unreal.TextureAddress.TA_CLAMP,
            address_y=unreal.TextureAddress.TA_CLAMP)
        for name, value in settings.items():
            texture.set_editor_property(name, value)
        assert (texture.blueprint_get_size_x(), texture.blueprint_get_size_y()) == BACKGROUND_CANVAS
        assert all(texture.get_editor_property(name) == value for name, value in settings.items())
        assert unreal.EditorAssetLibrary.save_loaded_asset(texture)

        configure_background_material(unreal, material, texture)
        assert unreal.EditorAssetLibrary.save_loaded_asset(material)
        after = material_state(unreal, material)
        assert after['parent'] == material_before['parent']
        assert after['AtlasTexture'] == texture.get_path_name()
        assert all(after[name] == value for name, value in BACKGROUND_SCALARS.items())
        assert all(after[name] == list(value) for name, value in BACKGROUND_VECTORS.items())
        report.update(texture=texture.get_path_name(), material=material.get_path_name(),
                      material_after=after,
                      texture_settings={name: str(value) for name, value in settings.items()})

        protected_after = protected_snapshot(root, intended)
        report['protected_assets'] = len(before)
        report['protected_changes'] = [path for path in sorted(set(before) | set(protected_after))
                                       if before.get(path) != protected_after.get(path)]
        assert not report['protected_changes'], 'Protected lobby/map/character files changed.'
        assert all(sha(root / path) == digest for path, digest in source_before.items()), 'Source artwork changed.'
        report.update(passed=True, protected_assets_unchanged=True, source_pngs_unchanged=True,
                      assets_before=changed_before,
                      assets_after={str(path.relative_to(root)): sha(path) for path in intended})
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        (out / 'Import.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    unreal.log('LOBBY_PIXEL_BACKGROUND_IMPORTED: approved repaint and native grid; other assets unchanged.')


if __name__ == '__main__':
    main()
