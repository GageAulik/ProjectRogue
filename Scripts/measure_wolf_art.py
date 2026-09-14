"""Measure untouched Wolf source PNGs; write JSON/native UV metadata only."""
from pathlib import Path
import ast
import hashlib
import json
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource' / 'Wayfarer'

# Reuse the maintained run-length alpha component analyzer without executing
# its whole-project import/generation driver.
parsed = ast.parse((ROOT / 'Scripts' / 'analyze_animation_layouts.py').read_text())
component_function = next(node for node in parsed.body if isinstance(node, ast.FunctionDef) and node.name == 'components')
exec(compile(ast.Module(body=[component_function], type_ignores=[]), 'alpha_components', 'exec'))

motion = ART / 'WolfMotion.png'
original_hash = hashlib.sha256(motion.read_bytes()).hexdigest()
image = Image.open(motion)
assert image.mode == 'RGBA', 'The final Wolf source must contain its native alpha'
alpha = np.asarray(image)[:, :, 3]
width, height = image.size
parts = components(alpha > 20)
assert len(parts) == 20, 'Expected twenty isolated complete poses'
parts.sort(key=lambda b: int((b[1] + b[3]) / 2 / (height / 5)) * 4 + int((b[0] + b[2]) / 2 / (width / 4)))
masks = []
for part in parts:
    mask = np.zeros_like(alpha, dtype=bool)
    for index in range(0, len(part[5]), 4):
        left, y = part[5][index]
        right, _ = part[5][index + 1]
        mask[y, left:right] = True
    masks.append(mask)
all_poses = np.logical_or.reduce(masks)
frames = []
for index, (part, mask) in enumerate(zip(parts, masks)):
    x0, y0, x1, y1 = part[:4]
    assert int((y0 + y1) / 2 / (height / 5)) * 4 + int((x0 + x1) / 2 / (width / 4)) == index
    rect = [max(0, x0 - 2), max(0, y0 - 2), min(width, x1 + 2), min(height, y1 + 2)]
    points = np.asarray(part[5], dtype=float) / [width, height]
    planes = []
    for angle in np.linspace(0, 2 * np.pi, 16, endpoint=False):
        normal = np.array([np.cos(angle), np.sin(angle)])
        support = float((points @ normal).max()) + .5 / width * abs(normal[0]) + .5 / height * abs(normal[1])
        planes.append([float(normal[0]), float(normal[1]), support, 1.])
    # Keep pixel density constant. The pivot lies under the opaque body, not at
    # the sword-inclusive bounding-box center or a single flying gait foot.
    body_y, body_x = np.where(mask & (alpha > 100))
    body_x = body_x[body_x < x0 + (x1 - x0) * .75]
    pivot = [float(np.median(body_x)), float(y1)]
    fy, fx = np.where(all_poses & ~mask)
    foreign = np.column_stack(((fx + .5) / width, (fy + .5) / height))
    kept = np.ones(len(foreign), dtype=bool)
    for nx, ny, support, _ in planes:
        kept &= foreign @ np.array([nx, ny]) <= support
    assert not kept.any(), f'Frame {index} admits neighboring pose pixels'
    own_y, own_x = np.where(mask)
    own = np.column_stack(((own_x + .5) / width, (own_y + .5) / height))
    retained = np.ones(len(own), dtype=bool)
    for nx, ny, support, _ in planes:
        retained &= own @ np.array([nx, ny]) <= support
    assert retained.all(), f'Frame {index} clips its own pose'
    nominal = [index % 4 * width / 4, index // 4 * height / 5,
               (index % 4 + 1) * width / 4, (index // 4 + 1) * height / 5]
    frames.append({'index': index, 'alpha_bounds': part[:4], 'rect': rect, 'pivot': pivot,
                   'clip_planes': planes, 'nominal_cell': nominal,
                   'crosses_nominal_cell': x0 < nominal[0] or x1 > nominal[2] or y0 < nominal[1] or y1 > nominal[3],
                   'own_pose_pixels_retained': int(retained.sum()), 'neighbor_pose_pixels_admitted': int(kept.sum())})

report = {'source': str(motion), 'sha256': original_hash, 'size': [width, height], 'grid': [4, 5],
          'source_processing': 'None; original pixels untouched', 'alpha_component_threshold': 20,
          'pivot_method': 'Opaque body horizontal median excluding sword-side outer quarter; measured lower foot baseline. Fixed pixels per world unit across every frame.',
          'frames': frames}
(ART / 'WolfFrameMeasurements.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
lines = ['// Measured from the unchanged WolfMotion.png by Scripts/measure_wolf_art.py.',
         '// Full alpha/anchor/isolation evidence: ArtSource/Wayfarer/WolfFrameMeasurements.json.',
         'namespace RogueWolfFrames {', 'struct FSource { double UV[6]; double Planes[16][4]; };',
         'static const FSource Frames[] = {']
for frame in frames:
    x0, y0, x1, y1 = frame['rect']
    px, py = frame['pivot']
    values = [x0 / width, y0 / height, x1 / width, y1 / height, px / width, py / height]
    uv = ','.join(f'{v:.9f}' for v in values)
    planes = ','.join('{' + ','.join(f'{v:.9f}' for v in p) + '}' for p in frame['clip_planes'])
    lines.append(f'    {{{{{uv}}},{{{planes}}}}},')
lines += ['};', '}', 'static void ApplyWolfMeasuredFrames(URogueAnimationProfile* Profile)', '{',
          '    for(int32 Index=0; Index<UE_ARRAY_COUNT(RogueWolfFrames::Frames); ++Index)', '    {',
          '        const auto& S=RogueWolfFrames::Frames[Index]; FRogueAnimationFrame F;',
          '        F.UVMin=FVector2D(S.UV[0],S.UV[1]); F.UVMax=FVector2D(S.UV[2],S.UV[3]); F.Anchor=FVector2D(S.UV[4],S.UV[5]);',
          '        for(const auto& P:S.Planes) F.ClipPlanes.Add(FVector4(P[0],P[1],P[2],P[3]));',
          '        Profile->FrameLayouts.Add(Index,MoveTemp(F));', '    }', '}']
(ROOT / 'Source' / 'ProjectRogue' / 'RogueWolfFrames.inl').write_text('\n'.join(lines) + '\n', encoding='utf-8')
assert hashlib.sha256(motion.read_bytes()).hexdigest() == original_hash

relics = ART / 'WolfRelics.png'
relic_hash = hashlib.sha256(relics.read_bytes()).hexdigest()
relic_image = Image.open(relics)
assert relic_image.mode == 'RGBA' and relic_image.size == (1254, 1254)
relic_alpha = np.asarray(relic_image)[:, :, 3]
relic_parts = [p for p in components(relic_alpha > 20) if p[4] > 200]
assert len(relic_parts) == 4
entries = []
for name, source_index, square in (
        ('Portrait', 0, [20, 0, 609]), ('ExilesSword/RiversteelSword', 1, [663, 5, 591]),
        ('FerrymansFang', 2, [0, 607, 647]), ('OathOfTheLost', 3, [621, 615, 633])):
    x, y, side = square
    box = relic_parts[source_index][:4]
    assert x <= box[0] and y <= box[1] and x + side >= box[2] and y + side >= box[3]
    assert x >= 0 and y >= 0 and x + side <= 1254 and y + side <= 1254
    for other, part in enumerate(relic_parts):
        if other != source_index:
            ox0, oy0, ox1, oy1 = part[:4]
            assert x + side <= ox0 or x >= ox1 or y + side <= oy0 or y >= oy1, f'{name} overlaps another subject'
    entries.append({'name': name, 'alpha_bounds': box, 'square_pixels': square,
                    'uv_min': [x / 1254, y / 1254], 'uv_size': [side / 1254, side / 1254]})
(ART / 'WolfRelicRegions.json').write_text(json.dumps({
    'source': str(relics), 'sha256': relic_hash, 'size': [1254, 1254],
    'source_processing': 'None; square sampling preserves aspect without resampling', 'regions': entries}, indent=2), encoding='utf-8')
assert hashlib.sha256(relics.read_bytes()).hexdigest() == relic_hash
print(f'Wolf: {len(frames)} measured poses, all own pixels retained and zero neighbor pose pixels admitted above alpha20.')
print('Relics: portrait plus three isolated square sword regions; source hashes unchanged.')
