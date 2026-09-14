"""Unreal only: build study profiles from measured, isolated pose atlases.

Import /Game/Art/ArtPreview/T_{Keiana,Hoplite}Study first. Metadata lives next to
the original PNGs as KeianaStudyFrames.json and HopliteStudyFrames.json. The
metadata names the processed atlas and records both original and processed
hashes. No production profile, project config, saved game, or PNG is modified.
"""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
destination = '/Game/Art/ArtPreview'
profile_class = unreal.load_class(None, '/Script/ProjectRogue.RogueAnimationProfile')
assert profile_class
reports = []
for name in ('KeianaStudy', 'HopliteStudy'):
    art = root / 'ArtSource' / 'ArtPreview'
    metadata = json.loads((art / f'{name}Frames.json').read_text(encoding='utf-8'))
    source = art / metadata['source']
    assert source.parent == art and source.suffix == '.png'
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    assert digest == metadata['sha256'], f'Re-measure changed study: {name}'
    if 'original_source' in metadata:
        assert hashlib.sha256((art / metadata['original_source']).read_bytes()).hexdigest() == metadata['original_sha256']
    assert metadata['grid'] == [4, 4] and len(metadata['frames']) == 16
    texture = unreal.load_asset(f'{destination}/T_{name}')
    assert texture, f'Import the original whole texture first: {name}'
    asset_path = f'{destination}/DA_{name}'
    profile = unreal.load_asset(asset_path) if unreal.EditorAssetLibrary.does_asset_exist(asset_path) else None
    if profile is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', profile_class)
        profile = unreal.AssetToolsHelpers.get_asset_tools().create_asset(f'DA_{name}', destination, profile_class, factory)
    assert profile
    profile.set_editor_property('texture', texture)
    profile.set_editor_property('columns', 4)
    profile.set_editor_property('rows', 4)
    width, height = metadata['size']
    layouts = {}
    for frame in metadata['frames']:
        assert 0 <= frame['index'] < 16 and frame['index'] not in layouts
        assert frame.get('neighbor_pose_pixels_admitted', 0) == 0
        x0, y0, x1, y1 = frame['rect']
        px, py = frame['pivot']
        assert 0 <= x0 < x1 <= width and 0 <= y0 < y1 <= height
        assert 0 <= px <= width and 0 <= py <= height
        layout = unreal.RogueAnimationFrame()
        layout.set_editor_property('uv_min', unreal.Vector2D(x0 / width, y0 / height))
        layout.set_editor_property('uv_max', unreal.Vector2D(x1 / width, y1 / height))
        layout.set_editor_property('anchor', unreal.Vector2D(px / width, py / height))
        planes = frame.get('clip_planes', [])
        assert len(planes) in (0, 16)
        layout.set_editor_property('clip_planes', [unreal.Vector4(*p) for p in planes])
        layouts[frame['index']] = layout
    profile.set_editor_property('frame_layouts', layouts)
    clips = {}
    # These are presentation rows only. Gameplay continues reading the hidden
    # original sprite and its attack-release clock, never these nominal rates.
    for state, first, count, loop in [('IDLE', 0, 4, True), ('MOVE', 4, 4, True),
                                     ('ATTACK', 8, 4, False), ('HIT', 0, 1, False),
                                     ('DEATH', 12, 4, False), ('DODGE', 4, 4, False)]:
        clip = unreal.RogueAnimationClip()
        for key, value in dict(first_frame=first, frame_count=count, frames_per_second=8., loop=loop,
                               release_frame=min(2, count - 1)).items():
            clip.set_editor_property(key, value)
        clips[getattr(unreal.RogueAnimationState, state)] = clip
    profile.set_editor_property('clips', clips)
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile)
    assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
    reports.append(dict(profile=asset_path, texture=f'{destination}/T_{name}', source_sha256=digest,
                        frames=16, raster_processing=metadata['raster_processing'], gameplay_timing='Original sprite retained'))
(root / 'Saved' / 'ArtPreviewCharacterImport.json').write_text(json.dumps(reports, indent=2), encoding='utf-8')
unreal.log('Isolated painted study profiles saved with measured anchors; production profiles unchanged.')
