"""Measure source-sheet poses without changing source images.

Usage: python measure_pose_ownership.py [Atalanta Hecate Hoplite Keiana]
Writes per-character versioned JSON and a combined Pose-Measurements.json.
Bounds are exclusive [left, top, right, bottom]; mask spans are absolute
[y, left, right]. Pixel membership, not the bounding rectangle, is authoritative.
"""
from pathlib import Path
from PIL import Image
from array import array
import hashlib
from io import BytesIO
import json
import sys
import argparse

ROOT = Path(__file__).resolve().parent
CORE_ALPHA = 96
FRINGE_ALPHA = 20
UNOWNED = 255
POSE_COLUMNS = 4
POSE_ROWS = 6


def source_grid(width, height, columns=POSE_COLUMNS, rows=POSE_ROWS):
    if width <= 0 or height <= 0:
        raise ValueError(f'Invalid source size {width}x{height}')
    # Generation may return e.g. 1254x1254: its 4x6 layout cells are
    # 313.5x209. Only the layout divisions are fractional; image pixels,
    # crop boundaries and ownership spans remain integer coordinates.
    if columns <= 0 or rows <= 0:
        raise ValueError(f'Invalid pose grid {columns}x{rows}')
    return width / columns, height / rows


def measure(name, columns=POSE_COLUMNS, rows=POSE_ROWS, source_filename=None, min_body_pixels=5000):
    path = ROOT / (source_filename or (name + '-Source.png'))
    source_bytes = path.read_bytes()
    image = Image.open(BytesIO(source_bytes)).convert('RGBA')
    width, height = image.size
    cell_width, cell_height = source_grid(width, height, columns, rows)
    pose_count = columns * rows
    alpha = image.getchannel('A').tobytes()
    labels = array('i', [-1]) * (width * height)
    components = []
    for pos, value in enumerate(alpha):
        if value < CORE_ALPHA or labels[pos] >= 0:
            continue
        cid = len(components)
        labels[pos] = cid
        stack = [pos]
        points = []
        left, top, right, bottom = width, height, 0, 0
        sum_x = sum_y = 0
        while stack:
            current = stack.pop()
            y, x = divmod(current, width)
            points.append(current)
            left = min(left, x)
            top = min(top, y)
            right = max(right, x + 1)
            bottom = max(bottom, y + 1)
            sum_x += x
            sum_y += y
            neighbors = (current - 1 if x else -1,
                         current + 1 if x < width - 1 else -1,
                         current - width, current + width)
            for nxt in neighbors:
                # The repaired Atalanta sheet has a soft-alpha bridge between
                # the last row's second/third poses. Their original visible
                # silhouettes are separated by this verified empty column.
                if name == 'Atalanta' and y >= cell_height * 5 and nxt >= 0:
                    nx = nxt % width
                    split_x = cell_width * 2
                    if (x < split_x <= nx) or (nx < split_x <= x):
                        continue
                if 0 <= nxt < width * height and labels[nxt] < 0 and alpha[nxt] >= CORE_ALPHA:
                    labels[nxt] = cid
                    stack.append(nxt)
        components.append(dict(id=cid, pixels=points, count=len(points),
                               bounds=[left, top, right, bottom],
                               centroid=[sum_x / len(points), sum_y / len(points)],
                               seed=[pos % width, pos // width]))
    mains = [c for c in components if c['count'] >= min_body_pixels]
    if len(mains) != pose_count:
        raise ValueError(f'{name}: expected {pose_count} separate body components, got {len(mains)}; bounds={[(c["count"], c["bounds"]) for c in mains]}')
    by_frame = {}
    for comp in mains:
        cx, cy = comp['centroid']
        index = int(cy // cell_height) * columns + int(cx // cell_width)
        if index in by_frame:
            raise ValueError(f'{name}: ambiguous frame {index}')
        by_frame[index] = [comp]
    if sorted(by_frame) != list(range(pose_count)):
        raise ValueError(f'{name}: incomplete frame assignment {sorted(by_frame)}')

    def nearest_frame(comp):
        cx, cy = comp['centroid']
        # Authored detached cast curls, bolt specks and blink streaks.
        if name == 'Hecate':
            # These measured regions use the original 256-pixel cell basis.
            # Normalize only the assignment coordinates, never source artwork.
            hx, hy = cx * 256 / cell_width, cy * 256 / cell_height
            if 500 <= hy < 775 and 256 <= hx < 512:
                return 9
            if 550 <= hy < 650 and 700 <= hx < 835:
                return 10
            if 775 <= hy < 1025 and 250 <= hx < 495:
                return 13
            if 775 <= hy < 1025 and 495 <= hx < 620:
                return 14
        return min(by_frame, key=lambda i: sum((v - t) ** 2 for v, t in zip(
            comp['centroid'], by_frame[i][0]['centroid'])))

    ignored = []
    for comp in components:
        if comp['count'] >= min_body_pixels:
            continue
        if comp['count'] < 16:
            ignored.append(comp)
            continue
        by_frame[nearest_frame(comp)].append(comp)

    core_owner = bytearray([UNOWNED]) * (width * height)
    for index, owned in by_frame.items():
        for comp in owned:
            for pos in comp['pixels']:
                core_owner[pos] = index
    owner = bytearray(core_owner)
    fringe_distance = bytearray([255]) * (width * height)
    # Keep only the nearby antialiased fringe. Do not retain a sheet-sized haze.
    for pos, index in enumerate(core_owner):
        if index == UNOWNED:
            continue
        y, x = divmod(pos, width)
        if 0 < x < width - 1 and 0 < y < height - 1 and all(
                core_owner[p] == index for p in (pos - 1, pos + 1, pos - width, pos + width)):
            continue
        for dy in range(-2, 3):
            yy = y + dy
            if not 0 <= yy < height:
                continue
            for dx in range(-2, 3):
                xx = x + dx
                if not 0 <= xx < width:
                    continue
                candidate = yy * width + xx
                distance = dx * dx + dy * dy
                if (core_owner[candidate] == UNOWNED and alpha[candidate] > FRINGE_ALPHA and
                        (distance < fringe_distance[candidate] or
                         (distance == fringe_distance[candidate] and index < owner[candidate]))):
                    owner[candidate] = index
                    fringe_distance[candidate] = distance

    spans = [[] for _ in range(pose_count)]
    for y in range(height):
        x = 0
        while x < width:
            index = owner[y * width + x]
            if index == UNOWNED:
                x += 1
                continue
            start = x
            while x < width and owner[y * width + x] == index:
                x += 1
            spans[index].append([y, start, x])

    frames = []
    for index in range(pose_count):
        body = by_frame[index][0]
        parts = by_frame[index]
        rect = [min(s[1] for s in spans[index]), min(s[0] for s in spans[index]),
                max(s[2] for s in spans[index]), max(s[0] for s in spans[index]) + 1]
        core_rect = [min(c['bounds'][0] for c in parts), min(c['bounds'][1] for c in parts),
                     max(c['bounds'][2] for c in parts), max(c['bounds'][3] for c in parts)]
        edge_pixels = sum(1 for c in parts for p in c['pixels'] if
                          p % width in (0, width - 1) or p // width in (0, height - 1))
        bottom_points = [(p % width, p // width) for p in body['pixels']
                         if p // width >= body['bounds'][3] - 8]
        lower_mid = [(min(p[0] for p in bottom_points) + max(p[0] for p in bottom_points)) / 2,
                     body['bounds'][3] - 1]
        frames.append(dict(index=index, row=index // columns, column=index % columns,
                           core_bounds=core_rect, source_crop=rect,
                           body_bounds=body['bounds'], body_centroid=body['centroid'],
                           lower_silhouette_anchor_candidate=lower_mid,
                           source_edge_core_pixels=edge_pixels,
                           components=[{k: v for k, v in c.items() if k != 'pixels'} for c in parts],
                           ownership_spans=spans[index]))
    overlaps = []
    for a in frames:
        ax0, ay0, ax1, ay1 = a['source_crop']
        for b in frames[a['index'] + 1:]:
            bx0, by0, bx1, by1 = b['source_crop']
            if max(ax0, bx0) < min(ax1, bx1) and max(ay0, by0) < min(ay1, by1):
                overlaps.append([a['index'], b['index']])
    result = dict(character=name, source=path.name,
                  source_sha256=hashlib.sha256(source_bytes).hexdigest(),
                  size=[width, height], grid=[columns, rows], min_body_component_pixels=min_body_pixels,
                  cell_size=[cell_width, cell_height], core_alpha_threshold=CORE_ALPHA,
                  fringe_alpha_greater_than=FRINGE_ALPHA, fringe_radius_chebyshev=2,
                  bounds_convention='[left,top,right,bottom], right/bottom exclusive',
                  mask_convention='absolute [y,left,right] spans; right exclusive; unique ownership',
                  anchor_note='Lower silhouette candidate is measured, not a final pivot: weapons, cloth, levitation and death can invalidate it. Register to body/ground separately; never recenter using whole-box width.',
                  segmentation_note=(f'Last-row connectivity is split at x{cell_width * 2} to separate a soft-alpha bridge between poses21/22; output alpha still needs thresholding.' if name == 'Atalanta' else 'No authored connectivity split required.'),
                  overlapping_crop_pairs=overlaps,
                  ignored_small_components=len(ignored),
                  ignored_small_component_pixels=sum(c['count'] for c in ignored),
                  frames=frames)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('names', nargs='*')
    parser.add_argument('--strip', action='store_true', help='Measure <name>.png as a four-pose horizontal strip')
    parser.add_argument('--min-body-pixels', type=int, default=5000)
    args = parser.parse_args()
    names = args.names or (['Hoplite-Attack-Revision', 'Hoplite-Dodge-Revision', 'Hoplite-Hit-Revision']
                           if args.strip else ['Atalanta', 'Hecate', 'Hoplite', 'Keiana'])
    if args.min_body_pixels <= 0:
        parser.error('--min-body-pixels must be positive')
    index_path = ROOT / 'Pose-Measurements.json'
    aggregate = json.loads(index_path.read_text()) if index_path.exists() else {}
    for name in names:
        result = measure(name, columns=4, rows=1 if args.strip else 6,
                         source_filename=name + '.png' if args.strip else None,
                         min_body_pixels=args.min_body_pixels)
        digest = result['source_sha256'][:10]
        versioned = ROOT / f'{name}-Measurements-{digest}.json'
        versioned.write_text(json.dumps(result, separators=(',', ':')), encoding='utf-8')
        aggregate[name] = dict(file=versioned.name, source_sha256=result['source_sha256'],
                               size=result['size'], grid=result['grid'], cell_size=result['cell_size'],
                               frame_count=len(result['frames']),
                               overlapping_crop_pairs=result['overlapping_crop_pairs'],
                               source_edge_frames=[f['index'] for f in result['frames'] if f['source_edge_core_pixels']])
        print(name, versioned.name, 'overlap', result['overlapping_crop_pairs'],
              'edge', aggregate[name]['source_edge_frames'])
    index_path.write_text(json.dumps(aggregate, indent=2), encoding='utf-8')


if __name__ == '__main__':
    main()
