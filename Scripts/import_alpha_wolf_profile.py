"""Unreal-only: create the new AlphaWolf profile from measured, unchanged source art."""
from pathlib import Path
import hashlib
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
source = root / 'ArtSource/Pan/AlphaWolf.png'
metadata = json.loads((root / 'ArtSource/Pan/AlphaWolfFrames.json').read_text(encoding='utf-8'))
assert hashlib.sha256(source.read_bytes()).hexdigest() == metadata['sha256'], 'Re-measure if the original source changes'
assert metadata['grid'] == [4, 4] and len(metadata['frames']) == 16
texture_path = '/Game/Art/Pan/T_AlphaWolf'
texture = unreal.load_asset(texture_path)
assert texture, 'Import the untouched Pan texture before creating its profile'
profile_class = unreal.load_class(None, '/Script/ProjectRogue.RogueAnimationProfile')
assert profile_class
# The shared resolver already searches this directory. No existing profile/config is changed.
destination = '/Game/Art/Animations'
path = destination + '/DA_AlphaWolf'
asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if asset is None:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', profile_class)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_AlphaWolf', destination, profile_class, factory)
assert asset
asset.set_editor_property('texture', texture)
asset.set_editor_property('columns', 4)
asset.set_editor_property('rows', 4)
width, height = metadata['size']
layouts = {}
for frame in metadata['frames']:
    assert frame['neighbor_pose_pixels_admitted'] == 0 and len(frame['clip_planes']) == 16
    x0, y0, x1, y1 = frame['rect']
    px, py = frame['pivot']
    layout = unreal.RogueAnimationFrame()
    layout.set_editor_property('uv_min', unreal.Vector2D(x0/width, y0/height))
    layout.set_editor_property('uv_max', unreal.Vector2D(x1/width, y1/height))
    layout.set_editor_property('anchor', unreal.Vector2D(px/width, py/height))
    layout.set_editor_property('clip_planes', [unreal.Vector4(*p) for p in frame['clip_planes']])
    layouts[frame['index']] = layout
asset.set_editor_property('frame_layouts', layouts)
clips = {}
for spec in metadata['clips']:
    clip = unreal.RogueAnimationClip()
    for key, value in dict(first_frame=spec['first'], frame_count=spec['count'], frames_per_second=spec['fps'],
                           loop=spec['loop'], release_frame=spec['release']).items():
        clip.set_editor_property(key, value)
    clips[getattr(unreal.RogueAnimationState, spec['state'])] = clip
asset.set_editor_property('clips', clips)
assert unreal.EditorAssetLibrary.save_loaded_asset(asset)
assert hashlib.sha256(source.read_bytes()).hexdigest() == metadata['sha256']
report = dict(profile=path, texture=texture_path, source_sha256=metadata['sha256'],
              frame_count=len(layouts), clips=metadata['clips'], raster_processing='None')
(root / 'Saved/AlphaWolfProfileImport.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('AlphaWolf profile imported: sixteen measured poses, stable anchors, unchanged source pixels.')
