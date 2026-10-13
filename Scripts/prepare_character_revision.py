"""Freeze and pack the approved October 12 character preview for Unreal.

This is deterministic production preparation, not new artwork. Source PNGs,
ownership masks, source crops, logical sampling and registered foot pivots are
copied from the approved review. The originals are never modified.
"""
from pathlib import Path
from PIL import Image
import hashlib
import json
import math

ROOT = Path(__file__).resolve().parents[1]
PREVIEW = ROOT / 'ArtSource/CharacterPreview-20261012'
OUTPUT = ROOT / 'ArtSource/Characters-20261012'
APPROVED = OUTPUT / 'Approved'
PREPARED = OUTPUT / 'Prepared'
STATES = ('idle', 'move', 'attack', 'dodge', 'hit', 'death')
STABLE_IDS = {'Atalanta': 'Atalanta', 'Hecate': 'Hecate',
              'Hoplite': 'FallenHoplite', 'Keiana': 'StyxWolf'}
WORLD_UNITS_PER_PIXEL = 3


def sha(data):
    return hashlib.sha256(data).hexdigest()


def js_round(value):
    return math.floor(value + .5)


def freeze(name, expected=None):
    source = PREVIEW / name
    assert source.parent == PREVIEW and source.is_file(), name
    data = source.read_bytes()
    if expected:
        assert sha(data) == expected, f'Changed approved source: {name}'
    target = APPROVED / name
    if target.exists():
        assert target.read_bytes() == data, f'Approved snapshot differs: {name}; use a new revision directory'
    else:
        target.write_bytes(data)
    return data


def sample_frame(image, frame, ratio):
    """Match preview nearest sampling and its alpha >160 display threshold."""
    x, y, w, h = (frame[k] for k in ('x', 'y', 'w', 'h'))
    assert all(isinstance(v, int) for v in (x, y, w, h))
    assert 0 <= x < x+w <= image.width and 0 <= y < y+h <= image.height
    mask = bytearray(w*h)
    for yy, left, right in frame['ownershipSpans']:
        assert y <= yy < y+h and x <= left < right <= x+w
        start = (yy-y)*w+left-x
        mask[start:start+right-left] = b'\x01'*(right-left)
    width, height = max(1, js_round(w*ratio)), max(1, js_round(h*ratio))
    out = Image.new('RGBA', (width, height))
    source = image.load()
    pixels = out.load()
    for yy in range(height):
        sy = min(h-1, math.floor((yy+.5)*h/height))
        for xx in range(width):
            sx = min(w-1, math.floor((xx+.5)*w/width))
            if not mask[sy*w+sx]:
                continue
            r, g, b, a = source[x+sx, y+sy]
            if a > 160:
                pixels[xx, yy] = (r, g, b, 255)
    assert out.getbbox(), 'Empty prepared pose'
    pivot = [js_round(frame['anchorX']*ratio), js_round(frame['anchorY']*ratio)]
    return out, pivot


def main():
    APPROVED.mkdir(parents=True, exist_ok=True)
    PREPARED.mkdir(parents=True, exist_ok=True)
    manifest_bytes = freeze('manifest.json')
    freeze('Preview-Registration.json')
    manifest = json.loads(manifest_bytes)
    sources = {}
    result = {'version': '20261012', 'approved_preview_manifest_sha256': sha(manifest_bytes),
              'world_units_per_logical_pixel': WORLD_UNITS_PER_PIXEL,
              'grid': [4, 6], 'state_order': list(STATES),
              'sampling': {'filter': 'nearest', 'source_sample': 'floor((destination+0.5)*source_extent/destination_extent)',
                           'size_and_anchor_rounding': 'floor(value+0.5), matching JavaScript Math.round',
                           'alpha': 'source alpha >160 becomes255; otherwise0',
                           'ownership': 'only approved absolute ownershipSpans may contribute pixels'},
              'characters': []}
    for char in manifest['characters']:
        name = char['name']
        assert name in STABLE_IDS
        frames = []
        for state in STATES:
            clip = char['clips'][state]
            source_name = clip.get('src', char['src'])
            source_hash = clip.get('sourceSha256', char['sourceSha256'])
            if source_name not in sources:
                raw = freeze(source_name, source_hash)
                sources[source_name] = {'sha256': sha(raw), 'image': Image.open(APPROVED/source_name).convert('RGBA')}
            image = sources[source_name]['image']
            ratio = clip.get('logicalScale', char['logicalScale'])
            assert len(clip['frames']) == 4
            for pose, frame in enumerate(clip['frames']):
                sampled, pivot = sample_frame(image, frame, ratio)
                frames.append({'index': len(frames), 'state': state, 'state_pose': pose,
                               'image': sampled, 'logical_pivot': pivot,
                               'approved_source': source_name, 'approved_source_sha256': source_hash,
                               'source_pose': frame['sourcePose'], 'source_rect': [frame['x'], frame['y'], frame['w'], frame['h']],
                               'source_pivot_in_crop': [frame['anchorX'], frame['anchorY']],
                               'source_logical_scale': ratio,
                               'approved_preview_duration_ms': frame['durationMs']})
        # One fixed foot pivot and identical padded cell size for every state.
        left = min(-f['logical_pivot'][0] for f in frames)
        top = min(-f['logical_pivot'][1] for f in frames)
        right = max(f['image'].width-f['logical_pivot'][0] for f in frames)
        bottom = max(f['image'].height-f['logical_pivot'][1] for f in frames)
        cell = [right-left+4, bottom-top+4]
        pivot = [2-left, 2-top]
        atlas = Image.new('RGBA', (cell[0]*4, cell[1]*6))
        for frame in frames:
            i = frame['index']
            image = frame.pop('image')
            px = (i % 4)*cell[0] + pivot[0]
            py = (i // 4)*cell[1] + pivot[1]
            x, y = px-frame['logical_pivot'][0], py-frame['logical_pivot'][1]
            atlas.paste(image, (x, y))
            frame['rect'] = [x, y, x+image.width, y+image.height]
            frame['pivot'] = [px, py]
            frame['logical_size'] = list(image.size)
            frame['logical_rgba_sha256'] = sha(image.tobytes())
            frame['clip_planes'] = []
            frame['neighbor_pose_pixels_admitted'] = 0
        filename = f'{name}-Atlas.png'
        atlas.save(PREPARED/filename)
        idle_ms = sum(f['approved_preview_duration_ms'] for f in frames if f['state']=='idle')
        move_ms = sum(f['approved_preview_duration_ms'] for f in frames if f['state']=='move')
        clips = []
        for state, fps, loop in [('idle', 4000/idle_ms, True), ('move', 4000/move_ms, True),
                                 ('attack', 10., False), ('dodge', 20., False),
                                 ('hit', 28., False), ('death', 7., False)]:
            clips.append({'state': state, 'first_frame': STATES.index(state)*4, 'frame_count': 4,
                          'frames_per_second': fps, 'loop': loop, 'release_frame': 2})
        metadata = {'name': name, 'stable_character_id': STABLE_IDS[name], 'source': filename,
                    'sha256': sha((PREPARED/filename).read_bytes()), 'size': list(atlas.size),
                    'grid': [4, 6], 'cell_size': cell, 'cell_pivot': pivot,
                    'atlas_world_size': [v*WORLD_UNITS_PER_PIXEL for v in atlas.size],
                    'texture_path': f'/Game/Art/Characters20261012/T_{name}',
                    'profile_path': f'/Game/Art/Characters20261012/DA_{name}',
                    'facing': 'Source faces right; existing runtime mirrors around the registered foot anchor',
                    'clips': clips, 'frames': frames}
        meta_name = f'{name}-Frames.json'
        (PREPARED/meta_name).write_text(json.dumps(metadata, indent=2), encoding='utf-8')
        result['characters'].append({'name': name, 'stable_character_id': STABLE_IDS[name],
                                     'metadata': f'Prepared/{meta_name}', 'atlas_sha256': metadata['sha256'],
                                     'size': metadata['size'], 'cell_size': cell, 'cell_pivot': pivot,
                                     'atlas_world_size': metadata['atlas_world_size'], 'pose_count': len(frames)})
    result['approved_sources'] = {name: item['sha256'] for name, item in sources.items()}
    (OUTPUT/'Production-Manifest.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(json.dumps({'characters': result['characters'], 'source_count': len(sources),
                      'originals_modified': False, 'unreal_imported': False}))


if __name__ == '__main__':
    main()
