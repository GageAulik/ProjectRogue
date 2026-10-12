"""Preserve generated originals; sample aspect-preserving native lobby sprites.

No reference-game artwork is an input. Runtime alpha is clipped by the material.
"""
from pathlib import Path
import hashlib
import json
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource/LobbyRestart'
UNITS = 112.5 / 48.0
LIMITS = {
    'Pillar': (160, 320), 'Mirror': (224, 320), 'Shop': (224, 160),
    'Tent': (144, 192), 'Stash': (76, 64), 'DrapedWall': (256, 256),
    'Grotto': (144, 184), 'Library': (192, 144),
    'Dial': (512, 512),
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def record(name, image, anchor, source):
    target = ART / f'{name}.png'
    image.save(target)
    bounds = image.getchannel('A').point(lambda a: 255 if a >= 128 else 0).getbbox()
    return dict(name=name, source=source.name, source_sha256=digest(source),
                production=target.name, production_sha256=digest(target),
                native_dimensions=list(image.size), alpha128_bounds=list(bounds),
                native_alpha_size=[bounds[2]-bounds[0], bounds[3]-bounds[1]],
                anchor=anchor, asset=f'/Game/Art/LobbyRestart/T_Restart_{name}',
                world_units_per_native_pixel=UNITS)


entries = []
for name, limit in LIMITS.items():
    source = ART / f'{name}-Source.png'
    if not source.is_file():
        continue
    image = Image.open(source).convert('RGBA')
    # Keep the complete original canvas and ratio. Scale only; no painted edits.
    ratio = min((limit[0]-8)/image.width, (limit[1]-8)/image.height)
    size = (max(1, round(image.width*ratio)), max(1, round(image.height*ratio)))
    sampled = image.resize(size, Image.Resampling.NEAREST)
    output = Image.new('RGBA', (size[0]+8, size[1]+8))
    output.paste(sampled, (4, 4))
    bounds = output.getchannel('A').point(lambda a: 255 if a >= 128 else 0).getbbox()
    assert bounds and bounds[0] > 0 and bounds[1] > 0
    # The foot is the center of the measured opaque base, including its gutter.
    anchor = [0.5, (bounds[3]-1)/output.height]
    entries.append(record(name, output, anchor, source))

source = ART / 'Paving-Source.png'
if source.is_file():
    image = Image.open(source).convert('RGBA').resize((128, 128), Image.Resampling.NEAREST)
    entries.append(record('Paving', image, [.5, .5], source))

source = ART / 'Campfire-Source.png'
if source.is_file():
    original = Image.open(source).convert('RGBA')
    # The approved original is 1774x887: fractional grid boundaries naturally
    # produce 443/444-pixel cells. Preserve its pixels and pad only right/bottom.
    source_cell_size = ((original.width+3)//4, (original.height+1)//2)
    source_cells = []
    source_bounds = []
    source_rects = []
    for index in range(8):
        column, row = index % 4, index // 4
        rect = (round(column*original.width/4), round(row*original.height/2),
                round((column+1)*original.width/4), round((row+1)*original.height/2))
        raw_cell = original.crop(rect)
        padding = (source_cell_size[0]-raw_cell.width, source_cell_size[1]-raw_cell.height)
        assert all(0 <= amount <= 1 for amount in padding)
        cell = Image.new('RGBA', source_cell_size)
        cell.paste(raw_cell, (0, 0))
        source_rects.append(dict(index=index, source_crop_rectangle=list(rect),
                                 unpadded_cell_dimensions=list(raw_cell.size),
                                 transparent_padding_right_bottom=list(padding)))
        bounds = cell.getchannel('A').point(lambda a: 255 if a >= 128 else 0).getbbox()
        assert bounds, f'Campfire frame {index} must contain opaque artwork'
        source_cells.append(cell)
        source_bounds.append(bounds)
    union = (min(b[0] for b in source_bounds), min(b[1] for b in source_bounds),
             max(b[2] for b in source_bounds), max(b[3] for b in source_bounds))
    union_size = (union[2]-union[0], union[3]-union[1])
    ratio = min(40/union_size[0], 42/union_size[1])
    sampled_size = (max(1, round(union_size[0]*ratio)), max(1, round(union_size[1]*ratio)))
    paste_offset = ((48-sampled_size[0])//2, 45-sampled_size[1])
    shared_transform = dict(grid=[4, 2], source_atlas_dimensions=list(original.size),
                            source_grid_rounding='round each fractional boundary independently; Python ties-to-even',
                            source_grid_cells_equal_before_padding=(original.width % 4 == 0 and original.height % 2 == 0),
                            source_cell_dimensions=list(source_cell_size),
                            source_frame_rectangles=source_rects,
                            source_cell_normalization='transparent right/bottom padding only; no source pixel resizing',
                            source_union_alpha128_bounds_local=list(union),
                            uniform_scale=ratio, sampled_dimensions=list(sampled_size),
                            native_frame=[48, 48], paste_offset=list(paste_offset),
                            foot_bottom_baseline_exclusive=45, anchor=[.5, 44/48],
                            resampling='nearest', identical_transform_for_all_frames=True)
    transform_sha256 = hashlib.sha256(json.dumps(shared_transform, sort_keys=True,
                                                separators=(',', ':')).encode('utf-8')).hexdigest()
    atlas = Image.new('RGBA', (192, 96))
    frames = []
    frame_alpha_sizes = []
    for index in range(8):
        column, row = index % 4, index // 4
        # One union crop/scale/offset preserves each frame's shared foot. Flame
        # height must never resize or move the surrounding logs and stone ring.
        cell = source_cells[index].crop(union).resize(sampled_size, Image.Resampling.NEAREST)
        pose = Image.new('RGBA', (48, 48))
        pose.paste(cell, paste_offset)
        atlas.paste(pose, (column*48, row*48))
        pose_bounds = pose.getchannel('A').point(lambda a: 255 if a >= 128 else 0).getbbox()
        frame_alpha_sizes.append([pose_bounds[2]-pose_bounds[0], pose_bounds[3]-pose_bounds[1]])
        frames.append(dict(index=index, anchor=[.5, 44/48],
                           source_crop_rectangle=source_rects[index]['source_crop_rectangle'],
                           source_transparent_padding_right_bottom=source_rects[index]['transparent_padding_right_bottom'],
                           source_alpha128_bounds_local=list(source_bounds[index]),
                           shared_sampling_transform_sha256=transform_sha256,
                           sha256=hashlib.sha256(pose.tobytes()).hexdigest()))
    assert len({frame['sha256'] for frame in frames}) == 8, 'Campfire sampling must preserve eight distinct poses'
    entry = record('Campfire', atlas, [.5, 44/48], source)
    entry['frames'] = frames
    entry['native_frame'] = [48, 48]
    entry['shared_sampling_transform'] = shared_transform
    entry['shared_sampling_transform_sha256'] = transform_sha256
    entry['native_alpha_size'] = [max(size[axis] for size in frame_alpha_sizes) for axis in (0, 1)]
    entries.append(entry)

manifest = dict(status='Native assets prepared; runtime review required',
                reference_pixels_imported=False, world_units_per_native_pixel=UNITS,
                textures=entries)
(ART/'LobbyRestart-Manifest.json').write_text(json.dumps(manifest, indent=2)+'\n', encoding='utf-8')
# C++ dimensions and anchors are generated from exactly the production files.
lines = ['#pragma once', '#include "CoreMinimal.h"', 'namespace RogueLobbyRestartArt {',
         'struct FAsset { const TCHAR* Name; FVector2D Size, Anchor, AlphaSize; };',
         'inline const FAsset* Find(FName Name) {', 'static const FAsset Assets[] = {']
for entry in entries:
    size = entry.get('native_frame', entry['native_dimensions'])
    anchor = entry['anchor']
    alpha_size = entry['native_alpha_size']
    lines.append(' {TEXT("%s"),{%s.f,%s.f},{%.9ff,%.9ff},{%s.f,%s.f}},' %
                 (entry['name'], size[0], size[1], anchor[0], anchor[1], alpha_size[0], alpha_size[1]))
lines += ['};', 'for(const auto& Asset:Assets) if(Name==Asset.Name) return &Asset;',
          'return nullptr;', '}', '}']
(ROOT/'Source/ProjectRogue/RogueLobbyRestartArt.h').write_text('\n'.join(lines)+'\n', encoding='utf-8')
print(json.dumps({'textures': len(entries), 'manifest': str(ART/'LobbyRestart-Manifest.json')}))
