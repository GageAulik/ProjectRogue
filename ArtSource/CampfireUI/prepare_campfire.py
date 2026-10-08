"""Prepare the generated sheet on a fixed 64-pixel frame grid; no painted edits."""
from pathlib import Path
import hashlib
import json
from PIL import Image

ART = Path(__file__).resolve().parent
SOURCE = ART / 'Campfire-Generated.png'
original = Image.open(SOURCE).convert('RGBA')
width, height = original.size
native = Image.new('RGBA', (256, 128), (0, 0, 0, 0))
frames = []
digests = []
for index in range(8):
    column, row = index % 4, index // 4
    bounds = (round(column * width / 4), round(row * height / 2),
              round((column + 1) * width / 4), round((row + 1) * height / 2))
    cell = original.crop(bounds)
    frame = cell.resize((64, 64), Image.Resampling.NEAREST)
    alpha = frame.getchannel('A')
    occupied = alpha.point(lambda value: 255 if value >= 96 else 0).getbbox()
    assert occupied and occupied[0] >= 2 and occupied[2] <= 62
    assert occupied[1] >= 1 and occupied[3] <= 62
    native.paste(frame, (column * 64, row * 64))
    frame.save(ART / f'Campfire-Frame{index}.png')
    digests.append(hashlib.sha256(frame.tobytes()).hexdigest())
    frames.append({
        'index': index, 'source_cell_pixels': list(bounds),
        'source_visible_bounds_alpha96': list(cell.getchannel('A').point(lambda value: 255 if value >= 96 else 0).getbbox()),
        'native_visible_bounds_alpha96': list(occupied),
        'atlas_pixels': [column * 64, row * 64, 64, 64],
        'uv_min': [column / 4, row / 2], 'uv_size': [1 / 4, 1 / 2],
        'anchor': [0.5, 61 / 64],
        'native_frame_sha256': digests[-1],
    })
assert len(set(digests)) == 8, 'All eight generated animation phases must differ.'
assert len({frame['native_visible_bounds_alpha96'][3] for frame in frames}) == 1, 'Fire ring baseline must stay fixed.'
native.save(ART / 'Campfire.png')
native.resize((1024, 512), Image.Resampling.NEAREST).save(ART / 'Campfire-SamplingReview.png')
Image.open(ART / 'Campfire-Frame0.png').resize((512, 512), Image.Resampling.NEAREST).save(ART / 'Campfire-FirstFrame-Review.png')
(ART / 'Campfire-Animation-Review.gif').write_bytes(b'')
gif_frames = []
for index in range(8):
    frame = Image.open(ART / f'Campfire-Frame{index}.png').resize((256, 256), Image.Resampling.NEAREST)
    background = Image.new('RGBA', frame.size, (0, 0, 0, 255))
    background.alpha_composite(frame)
    gif_frames.append(background.convert('RGB'))
gif_frames[0].save(ART / 'Campfire-Animation-Review.gif', save_all=True, append_images=gif_frames[1:], duration=125, loop=0)
manifest = {
    'generator': 'built-in image_gen.imagegen', 'source': SOURCE.name,
    'source_dimensions': [width, height], 'source_sha256': hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
    'prompt': 'Campfire-Prompt.txt', 'production_source': 'Campfire.png',
    'production_sha256': hashlib.sha256((ART / 'Campfire.png').read_bytes()).hexdigest(),
    'production_dimensions': [256, 128], 'frame_dimensions': [64, 64],
    'columns': 4, 'rows': 2, 'frame_count': 8, 'frames_per_second': 8,
    'asset': '/Game/Art/CampfireUI/T_Campfire',
    'processing': 'Equal source grid cells resized to 64x64 with NEAREST. Generated RGBA alpha retained; no palette repaint, alpha thresholding, synthetic frames or reused torch art.',
    'frames': frames,
    'checks': {'eight_unique_frames': True, 'fixed_native_baseline': True,
               'genuine_transparency': min(native.getchannel('A').getextrema()) == 0,
               'no_source_overwrite': True},
    'limits': 'Sampling checks establish source geometry and distinct poses only. Actual menu rendering and human review establish animation and glow quality. Review GIF uses a black matte only for inspection; production PNG remains transparent.',
}
(ART / 'Campfire-Manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'production': str(ART / 'Campfire.png'), 'frames': len(frames), 'baseline': frames[0]['native_visible_bounds_alpha96'][3], 'sha256': manifest['production_sha256']}))
