"""Read untouched AlphaWolf pixels and write source-region metadata only."""
from pathlib import Path
import ast
import hashlib
import json
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'ArtSource/Pan/AlphaWolf.png'
source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
image = Image.open(SOURCE)
assert image.mode == 'RGBA' and image.size == (1254, 1254)
alpha = np.asarray(image)[:, :, 3]
assert alpha.min() == 0 and alpha.max() == 255
parsed = ast.parse((ROOT / 'Scripts/analyze_animation_layouts.py').read_text())
fn = next(n for n in parsed.body if isinstance(n, ast.FunctionDef) and n.name == 'components')
exec(compile(ast.Module(body=[fn], type_ignores=[]), 'alpha_components', 'exec'))
width, height = image.size
parts = components(alpha > 10)
assert len(parts) == 16
cell_index = lambda p: int((p[1] + p[3]) / 2 / (height / 4)) * 4 + int((p[0] + p[2]) / 2 / (width / 4))
parts.sort(key=cell_index)
masks = []
for part in parts:
    mask = np.zeros_like(alpha, dtype=bool)
    for i in range(0, len(part[5]), 4):
        left, y = part[5][i]
        right, _ = part[5][i + 1]
        mask[y, left:right] = True
    masks.append(mask)
all_poses = np.logical_or.reduce(masks)
frames = []
for index, (part, mask) in enumerate(zip(parts, masks)):
    assert cell_index(part) == index
    x0, y0, x1, y1 = part[:4]
    rect = [max(0, x0-2), max(0, y0-2), min(width, x1+2), min(height, y1+2)]
    points = np.asarray(part[5], dtype=float) / [width, height]
    planes = []
    for angle in np.linspace(0, 2*np.pi, 16, endpoint=False):
        normal = np.array([np.cos(angle), np.sin(angle)])
        support = float((points @ normal).max()) + .5/width*abs(normal[0]) + .5/height*abs(normal[1])
        planes.append([float(normal[0]), float(normal[1]), support, 1.0])
    yy, xx = np.where(mask & (alpha > 100))
    torso = (xx >= x0+.25*(x1-x0)) & (xx <= x0+.75*(x1-x0)) & (yy <= y0+.65*(y1-y0))
    assert torso.any()
    pivot = [float(np.median(xx[torso])), float(y1)]
    retained_counts = []
    for candidate in (mask, all_poses & ~mask):
        y, x = np.where(candidate)
        centers = np.column_stack(((x+.5)/width, (y+.5)/height))
        kept = np.ones(len(centers), dtype=bool)
        for nx, ny, support, _ in planes:
            kept &= centers @ np.array([nx, ny]) <= support
        retained_counts.append(int(kept.sum()))
    assert retained_counts[0] == int(mask.sum()) and retained_counts[1] == 0
    frames.append(dict(index=index, alpha_bounds=part[:4], rect=rect, pivot=pivot,
                       clip_planes=planes, own_pose_pixels_retained=retained_counts[0],
                       neighbor_pose_pixels_admitted=retained_counts[1]))
report = dict(source='ArtSource/Pan/AlphaWolf.png', sha256=source_hash, size=[width, height], grid=[4, 4],
              raster_processing='None; complete source PNG unchanged', alpha_component_threshold=10,
              orientation='All sixteen poses face right; renderer mirrors the same anchored pose for left-facing motion.',
              anchor_method='Opaque upper-torso horizontal median within the middle half of each silhouette, measured lower foot baseline. Uniform source-pixel scale across all frames.',
              clips=[dict(state='IDLE', first=0, count=4, fps=3., loop=True, release=0),
                     dict(state='MOVE', first=4, count=4, fps=10., loop=True, release=0),
                     dict(state='ATTACK', first=8, count=4, fps=8., loop=False, release=2),
                     dict(state='HIT', first=12, count=2, fps=14., loop=False, release=0),
                     dict(state='DEATH', first=14, count=2, fps=5., loop=False, release=0)], frames=frames)
(ROOT / 'ArtSource/Pan/AlphaWolfFrames.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash
print('AlphaWolf:16 whole measured poses; every own pixel retained and zero neighboring pose pixels above alpha10. Original hash unchanged:', source_hash)
