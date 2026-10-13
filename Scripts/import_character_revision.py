"""Unreal commandlet: import the approved October 12 playable character art.

Requires the editor build with RogueAnimationProfile.AtlasWorldSize. Imports
only eight versioned destination packages, preserves existing materials/maps,
backs up packages before replacing them, and verifies unrelated content bytes.
"""
from pathlib import Path
from datetime import datetime, timezone
import hashlib
import json
import math
import shutil
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
ART = ROOT / 'ArtSource/Characters-20261012'
DEST = '/Game/Art/Characters20261012'
STAMP = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S%fZ')
BACKUP = ROOT / 'Saved/CharacterRevisionBackup-20261012' / STAMP
REPORT = ROOT / 'Saved/Validation/Characters-20261012/Import.json'
NAMES = ('Atalanta', 'Hecate', 'Hoplite', 'Keiana')
LEGACY = {'Atalanta': 'AtalantaBow', 'Hecate': 'HecateStaff',
          'Hoplite': 'HopliteSpear', 'Keiana': 'StyxWolfSword'}
TARGETS = {f'Art/Characters20261012/{prefix}_{name}' for name in NAMES for prefix in ('T', 'DA')}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def snapshot_protected():
    result = {}
    for path in (ROOT/'Content').rglob('*'):
        if path.suffix.lower() not in ('.uasset', '.umap', '.uexp', '.ubulk'):
            continue
        relative = path.relative_to(ROOT/'Content')
        if relative.with_suffix('').as_posix() not in TARGETS:
            result[relative.as_posix()] = digest(path)
    return result


def backup(package):
    relative = Path(package.removeprefix('/Game/'))
    saved = []
    for suffix in ('.uasset', '.uexp', '.ubulk'):
        source = ROOT/'Content'/relative.with_suffix(suffix)
        if source.exists():
            target = BACKUP/'Content'/relative.with_suffix(suffix)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
            assert digest(target) == digest(source)
            saved.append(str(target.relative_to(ROOT)))
    return saved


def signature(profile):
    return {str(state): {'first_frame': int(clip.get_editor_property('first_frame')),
                        'frame_count': int(clip.get_editor_property('frame_count')),
                        'frames_per_second': float(clip.get_editor_property('frames_per_second')),
                        'loop': bool(clip.get_editor_property('loop')),
                        'release_frame': int(clip.get_editor_property('release_frame'))}
            for state, clip in profile.get_editor_property('clips').items()}


def main():
    manifest = json.loads((ART/'Production-Manifest.json').read_text(encoding='utf-8'))
    assert manifest['world_units_per_logical_pixel'] == 3
    assert manifest['grid'] == [4, 6] and len(manifest['characters']) == 4
    assert digest(ART/'Approved/manifest.json') == manifest['approved_preview_manifest_sha256']
    for source, expected in manifest['approved_sources'].items():
        assert digest(ART/'Approved'/source) == expected, f'Approved source changed: {source}'
    profile_class = unreal.load_class(None, '/Script/ProjectRogue.RogueAnimationProfile')
    assert profile_class, 'Build ProjectRogueEditor before importing'
    # Guard the new API before touching any asset.
    unreal.get_default_object(profile_class).get_editor_property('atlas_world_size')
    assert unreal.load_asset('/Game/Art/Animations/M_RogueAnimated'), 'Existing character material is missing'
    metadata = {}
    original_timing = {}
    for item in manifest['characters']:
        name = item['name']
        assert name in NAMES
        meta_path = ART/item['metadata']
        assert meta_path.parent == ART/'Prepared'
        meta = json.loads(meta_path.read_text(encoding='utf-8'))
        source = meta_path.parent/meta['source']
        assert source.parent == ART/'Prepared' and digest(source) == meta['sha256'] == item['atlas_sha256']
        assert meta['grid'] == [4, 6] and len(meta['frames']) == 24
        assert meta['atlas_world_size'] == [value*3 for value in meta['size']]
        assert meta['profile_path'] == f'{DEST}/DA_{name}' and meta['texture_path'] == f'{DEST}/T_{name}'
        old = unreal.load_asset(f'/Game/Art/Animations/DA_{LEGACY[name]}')
        assert old, f'Existing production clock not found: {LEGACY[name]}'
        old_clips = old.get_editor_property('clips')
        for state, duration in (('ATTACK', .4), ('HIT', 2/14), ('DEATH', 4/7), ('DODGE', .2)):
            clip = old_clips[getattr(unreal.RogueAnimationState, state)]
            count = int(clip.get_editor_property('frame_count'))
            fps = float(clip.get_editor_property('frames_per_second'))
            assert math.isclose(count/fps, duration, abs_tol=1e-6), f'{name} {state}: review changed legacy timing'
            if state == 'ATTACK':
                assert math.isclose(int(clip.get_editor_property('release_frame'))/count, .5, abs_tol=1e-6)
        original_timing[name] = signature(old)
        metadata[name] = meta
    protected_before = snapshot_protected()
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    reports = []
    for name in NAMES:
        meta = metadata[name]
        source = ART/'Prepared'/meta['source']
        texture_path, profile_path = meta['texture_path'], meta['profile_path']
        backups = backup(texture_path) + backup(profile_path)
        task = unreal.AssetImportTask()
        for key, value in {'filename': str(source), 'destination_path': DEST,
                           'destination_name': f'T_{name}', 'automated': True,
                           'save': True, 'replace_existing': True}.items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        texture = unreal.load_asset(texture_path)
        assert texture, texture_path
        settings = {'filter': unreal.TextureFilter.TF_NEAREST,
                    'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                    'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
                    'srgb': True, 'never_stream': True,
                    'address_x': unreal.TextureAddress.TA_CLAMP, 'address_y': unreal.TextureAddress.TA_CLAMP}
        for key, value in settings.items():
            texture.set_editor_property(key, value)
        # UE 5.8 UTexture2D::PreSave finishes asynchronous texture compilation.
        # Query afterward: GetSize can report the placeholder dimensions while
        # compilation is pending. Blueprint getters also have a source-size
        # fallback when no platform data exists in an editor commandlet.
        assert unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
        assert [texture.blueprint_get_size_x(), texture.blueprint_get_size_y()] == meta['size']
        profile = unreal.load_asset(profile_path)
        if profile is None:
            factory = unreal.DataAssetFactory()
            factory.set_editor_property('data_asset_class', profile_class)
            profile = tools.create_asset(f'DA_{name}', DEST, profile_class, factory)
        assert profile
        profile.set_editor_property('texture', texture)
        profile.set_editor_property('columns', 4)
        profile.set_editor_property('rows', 6)
        profile.set_editor_property('atlas_world_size', unreal.Vector2D(*meta['atlas_world_size']))
        width, height = meta['size']
        layouts = {}
        for frame in meta['frames']:
            x0, y0, x1, y1 = frame['rect']
            px, py = frame['pivot']
            assert 0 <= x0 < x1 <= width and 0 <= y0 < y1 <= height
            assert frame['neighbor_pose_pixels_admitted'] == 0
            layout = unreal.RogueAnimationFrame()
            layout.set_editor_property('uv_min', unreal.Vector2D(x0/width, y0/height))
            layout.set_editor_property('uv_max', unreal.Vector2D(x1/width, y1/height))
            layout.set_editor_property('anchor', unreal.Vector2D(px/width, py/height))
            layout.set_editor_property('clip_planes', [])
            layouts[frame['index']] = layout
        assert sorted(layouts) == list(range(24))
        profile.set_editor_property('frame_layouts', layouts)
        clips = {}
        for spec in meta['clips']:
            clip = unreal.RogueAnimationClip()
            for key in ('first_frame', 'frame_count', 'frames_per_second', 'loop', 'release_frame'):
                clip.set_editor_property(key, spec[key])
            clips[getattr(unreal.RogueAnimationState, spec['state'].upper())] = clip
        profile.set_editor_property('clips', clips)
        assert unreal.EditorAssetLibrary.save_loaded_asset(profile)
        reports.append({'name': name, 'stable_character_id': meta['stable_character_id'],
                        'texture': texture_path, 'profile': profile_path, 'source_sha256': meta['sha256'],
                        'size': meta['size'], 'atlas_world_size': meta['atlas_world_size'],
                        'frames': len(layouts), 'clips': signature(profile), 'backups': backups})
    protected_after = snapshot_protected()
    assert protected_after == protected_before, 'Unrelated content changed during import'
    for source, expected in manifest['approved_sources'].items():
        assert digest(ART/'Approved'/source) == expected
    report = {'status': 'passed', 'profiles': reports, 'original_timing': original_timing,
              'gameplay_attack_release_fraction': .5, 'world_units_per_logical_pixel': 3,
              'unrelated_packages_unchanged': len(protected_before),
              'materials_changed': False, 'maps_loaded_or_saved': False,
              'approved_sources_unchanged': True, 'backup_directory': str(BACKUP)}
    REPORT.parent.mkdir(parents=True, exist_ok=True)
    REPORT.write_text(json.dumps(report, indent=2), encoding='utf-8')
    unreal.log('APPROVED CHARACTER IMPORT PASSED ' + json.dumps({'profiles': 4, 'poses': 96,
                'unrelated_packages_unchanged': len(protected_before), 'report': str(REPORT)}))


if __name__ == '__main__':
    main()
