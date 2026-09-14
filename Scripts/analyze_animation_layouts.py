"""Read-only alpha-component measurements. Writes JSON metadata, never alters raster assets."""
from pathlib import Path
import json
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource' / 'Animations'

def components(alpha):
    parents = []
    boxes = []
    areas = []
    def find(i):
        while parents[i] != i:
            parents[i] = parents[parents[i]]
            i = parents[i]
        return i
    def union(a, b):
        a, b = find(a), find(b)
        if a == b: return
        parents[b] = a
    previous = []
    for y, row in enumerate(alpha):
        edges = np.flatnonzero(np.diff(np.r_[False, row, False]))
        raw = list(zip(edges[::2], edges[1::2]))
        merged = []
        for left, right in raw:
            if merged and left - merged[-1][1] <= 0:
                merged[-1] = (merged[-1][0], right)
            else: merged.append((left, right))
        current = []
        for left, right in merged:
            i = len(parents)
            parents.append(i)
            boxes.append((int(left), y, int(right), y + 1))
            areas.append(int(row[left:right].sum()))
            for old in previous:
                if old[2] >= y - 1 and left <= old[1] and right >= old[0]:
                    union(i, old[3])
            current.append((left, right, y, i))
        previous = [old for old in previous if old[2] >= y] + current
    groups = {}
    for i, box in enumerate(boxes):
        root = find(i)
        points = [(box[0],box[1]),(box[2],box[1]),(box[0],box[3]),(box[2],box[3])]
        if root not in groups: groups[root] = [*box, areas[i], points]
        else:
            group = groups[root]
            group[0] = min(group[0], box[0]); group[1] = min(group[1], box[1])
            group[2] = max(group[2], box[2]); group[3] = max(group[3], box[3]); group[4] += areas[i]
            group[5].extend(points)
    return [g for g in groups.values() if g[4] >= 30]

reports = {}
for source in sorted(ART.glob('*.png')):
    if source.stem.endswith('Rejected'): continue
    image = Image.open(source)
    if image.mode != 'RGBA':
        reports[source.stem] = {'error': 'Missing true alpha'}
        continue
    alpha = np.asarray(image)[:, :, 3] > 100
    width, height = image.size
    rows = 5 if source.stem.startswith(('Hero', 'Hecate', 'Atalanta')) else 8
    cell_w, cell_h = width / 4, height / rows
    groups = [[] for _ in range(4 * rows)]
    for box in components(alpha):
        x = (box[0] + box[2]) / 2
        y = (box[1] + box[3]) / 2
        index = min(rows - 1, int(y / cell_h)) * 4 + min(3, int(x / cell_w))
        groups[index].append(box)
    frames = []
    for index, parts in enumerate(groups):
        if not parts:
            frames.append({'index': index, 'error': 'No alpha component assigned'})
            continue
        box = [min(p[0] for p in parts), min(p[1] for p in parts), max(p[2] for p in parts), max(p[3] for p in parts)]
        nominal = [index % 4 * cell_w, index // 4 * cell_h, (index % 4 + 1) * cell_w, (index // 4 + 1) * cell_h]
        points = np.asarray([point for part in parts for point in part[5]], dtype=float) / [width,height]
        planes = []
        for angle in np.linspace(0, 2*np.pi, 16, endpoint=False):
            normal = np.array([np.cos(angle),np.sin(angle)])
            support = float((points @ normal).max()) + 2/width*abs(normal[0]) + 2/height*abs(normal[1])
            planes.append([float(normal[0]),float(normal[1]),support,1.])
        frames.append({'index': index, 'alpha_bounds': box, 'nominal_cell': nominal, 'clip_planes': planes,
                       'crosses_uniform_cell': box[0] < nominal[0] or box[1] < nominal[1] or box[2] > nominal[2] or box[3] > nominal[3],
                       'touches_image_edge': box[0] == 0 or box[1] == 0 or box[2] == width or box[3] == height,
                       'rect': [max(0, box[0] - 2), max(0, box[1] - 2), min(width, box[2] + 2), min(height, box[3] + 2)],
                       'pivot': [(index % 4 + .5) * cell_w, box[3]]})
    reports[source.stem] = {'size': [width, height], 'grid': [4, rows], 'frames': frames}
    problems = [f['index'] for f in frames if f.get('crosses_uniform_cell')]
    print(source.stem, 'crosses nominal cells:', problems)
(ART / 'frame-measurements.json').write_text(json.dumps(reports, indent=2), encoding='utf-8')

# Native metadata also protects uncooked/editor fallback profiles before a data asset is imported.
lines = ['// Generated from untouched source alpha by analyze_animation_layouts.py.',
         'namespace RogueMeasuredFrames {',
         'struct FSource { double UV[6]; double Planes[16][4]; };']
for name, report in reports.items():
    if 'error' in report: raise ValueError(f'{name}: {report["error"]}')
    width, height = report['size']
    lines += [f'static const FSource {name}[] = {{']
    for frame in report['frames']:
        if 'error' in frame: raise ValueError(f'{name}: {frame}')
        x0,y0,x1,y1 = frame['rect']; px,py = frame['pivot']
        uv=','.join(f'{v:.9f}' for v in [x0/width,y0/height,x1/width,y1/height,px/width,py/height])
        plane_text = ','.join('{'+','.join(f'{value:.9f}' for value in plane)+'}' for plane in frame['clip_planes'])
        lines.append(f'    {{{{{uv}}},{{{plane_text}}}}},')
    lines += ['};']
lines += ['}', 'static void ApplyMeasuredFrames(URogueAnimationProfile* Profile, const FString& Sheet)', '{',
          '    const RogueMeasuredFrames::FSource* Data = nullptr; int32 Count = 0;']
for name in reports:
    lines.append(f'    if (Sheet == TEXT("{name}")) {{ Data=RogueMeasuredFrames::{name}; Count=UE_ARRAY_COUNT(RogueMeasuredFrames::{name}); }}')
lines += ['    for (int32 Index=0; Index<Count; ++Index) {',
          '        const auto& S=Data[Index]; FRogueAnimationFrame F;',
          '        F.UVMin=FVector2D(S.UV[0],S.UV[1]); F.UVMax=FVector2D(S.UV[2],S.UV[3]); F.Anchor=FVector2D(S.UV[4],S.UV[5]);',
          '        for (const auto& P:S.Planes) F.ClipPlanes.Add(FVector4(P[0],P[1],P[2],P[3]));',
          '        Profile->FrameLayouts.Add(Index,MoveTemp(F));', '    }', '}']
(ROOT/'Source'/'ProjectRogue'/'RogueAnimationFrames.inl').write_text('\n'.join(lines)+'\n', encoding='utf-8')

