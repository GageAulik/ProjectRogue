"""Export one deterministic floor boundary for lobby rendering and movement.

The measured outline remains immutable evidence in Layout-Manifest.json. Exact
polygon edge intersections union it with two regular64-sided support discs.
No packages, raster grid, or runtime boolean approximation are involved.
"""
from pathlib import Path
import argparse
import hashlib
import json
import math
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / 'ArtSource/LobbyRestart/Layout-Manifest.json'
HEADER = ROOT / 'Source/ProjectRogue/RogueLobbyLayout.h'
SCENERY = ROOT / 'Source/ProjectRogue/RogueLobbyRestartScenery.cpp'
ART_HEADER = ROOT / 'Source/ProjectRogue/RogueLobbyRestartArt.h'
VERTICES = 64
CENTRAL_RADIUS = 565.0
FIRE_RADIUS = 110.0
EPS = 1e-9


def sub(a, b):
    return (a[0]-b[0], a[1]-b[1])


def cross(a, b):
    return a[0]*b[1]-a[1]*b[0]


def signed_area(points):
    return sum(cross(a, b) for a, b in edges(points)) / 2


def edges(points):
    return zip(points, points[1:]+points[:1])


def distance_to_segment(p, a, b):
    ab, ap = sub(b, a), sub(p, a)
    length2 = ab[0]*ab[0]+ab[1]*ab[1]
    t = max(0, min(1, (ap[0]*ab[0]+ap[1]*ab[1])/length2)) if length2 else 0
    return math.hypot(p[0]-a[0]-t*ab[0], p[1]-a[1]-t*ab[1])


def boundary_clearance(p, points):
    return min(distance_to_segment(p, a, b) for a, b in edges(points))


def contains(p, points):
    if boundary_clearance(p, points) < 1e-7:
        return True
    x, y = p
    return sum(1 for a, b in edges(points)
               if (a[1] > y) != (b[1] > y)
               and x < (b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0]) % 2 == 1


def intersection(a, b, c, d):
    """Return both edge parameters; reject unexpected overlapping edges."""
    r, s, delta = sub(b, a), sub(d, c), sub(c, a)
    denominator = cross(r, s)
    if abs(denominator) < EPS:
        if abs(cross(delta, r)) < EPS:
            r2 = r[0]*r[0]+r[1]*r[1]
            if r2:
                t0 = (delta[0]*r[0]+delta[1]*r[1])/r2
                cd = sub(d, a)
                t1 = (cd[0]*r[0]+cd[1]*r[1])/r2
                if min(t0, t1) < 1-EPS and max(t0, t1) > EPS:
                    raise ValueError('Unexpected collinear edge overlap')
        return None
    t, u = cross(delta, s)/denominator, cross(delta, r)/denominator
    if -EPS <= t <= 1+EPS and -EPS <= u <= 1+EPS:
        return max(0, min(1, t)), max(0, min(1, u))
    return None


def regular_disc(center, radius):
    return [(center[0]+radius*math.cos(2*math.pi*i/VERTICES),
             center[1]+radius*math.sin(2*math.pi*i/VERTICES))
            for i in range(VERTICES)]


def union_exterior(polygons):
    """Exact polygon arrangement: each classified span has no crossings."""
    polygons = [p if signed_area(p) > 0 else list(reversed(p)) for p in polygons]
    all_edges = [list(edges(p)) for p in polygons]
    exterior = []
    for index, polygon_edges in enumerate(all_edges):
        for a, b in polygon_edges:
            cuts = [0.0, 1.0]
            for other_index, other_edges in enumerate(all_edges):
                if index == other_index:
                    continue
                for c, d in other_edges:
                    hit = intersection(a, b, c, d)
                    if hit:
                        cuts.append(hit[0])
            cuts = sorted(set(round(t, 12) for t in cuts))
            point = lambda t: (a[0]+(b[0]-a[0])*t, a[1]+(b[1]-a[1])*t)
            for lo, hi in zip(cuts, cuts[1:]):
                if hi-lo < EPS:
                    continue
                midpoint = point((lo+hi)/2)
                if not any(contains(midpoint, other) for j, other in enumerate(polygons) if j != index):
                    exterior.append((point(lo), point(hi)))

    # Quantization only joins mathematically identical intersection endpoints.
    # It is much smaller than an exported float32 ULP, not a geometry sampler.
    key = lambda p: (round(p[0]*1e7), round(p[1]*1e7))
    positions, outgoing, incoming = {}, {}, {}
    for a, b in exterior:
        ka, kb = key(a), key(b)
        if ka == kb:
            continue
        positions.setdefault(ka, a)
        positions.setdefault(kb, b)
        assert ka not in outgoing and kb not in incoming, 'Boundary branches or overlapping spans'
        outgoing[ka], incoming[kb] = kb, ka
    assert set(outgoing) == set(incoming), 'Open union boundary'
    start = min(outgoing)
    current, loop = start, []
    while not loop or current != start:
        assert current not in loop, 'Boundary loops into itself'
        loop.append(current)
        current = outgoing[current]
    assert len(loop) == len(outgoing), 'Union must have one exterior and no holes'
    result = [positions[k] for k in loop]
    assert signed_area(result) > 0, 'Exterior must be counterclockwise'
    return result


def float32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def packed_hash(points):
    return hashlib.sha256(b''.join(struct.pack('<ff', *p) for p in points)).hexdigest()


def validate_simple(points):
    assert len(points) >= 3 and len(set(map(tuple, points))) == len(points)
    assert signed_area(points) > 0
    segments = list(edges(points))
    for i, (a, b) in enumerate(segments):
        assert math.dist(a, b) > 1e-5
        for j in range(i+1, len(segments)):
            if j == i+1 or (i == 0 and j == len(segments)-1):
                continue
            assert intersection(a, b, *segments[j]) is None, f'Self intersection {i}/{j}'


def final_blockers(layout, floor):
    blockers = [(s['foot_plan'], s['blocker_radius']) for s in layout['stations'] if s['index'] != 3]
    fire = layout['stations'][3]['foot_plan']
    blockers.append((fire, 36.0))
    text = SCENERY.read_text(encoding='utf-8')
    columns = text.split('const FColumn Columns[]={', 1)[1].split('};', 1)[0]
    records = re.findall(r'\{\{([-\d.]+)f,([-\d.]+)f\},(\d+)\}', columns)
    alpha_height = float(re.search(r'TEXT\("Pillar"\).*?\{[\d.]+f,([\d.]+)f\}\},', ART_HEADER.read_text())[1])
    origin, factor, scale = layout['reference_origin_xy'], layout['reference_units_to_screen_world'], layout['ground_screen_scale']
    pillar_records = []
    for x, y, height in records:
        foot = [(float(x)-origin[0])*factor, (origin[1]-float(y))*factor/scale]
        radius = 38*float(height)/alpha_height
        active = contains(foot, floor) and boundary_clearance(foot, floor) >= 11.99
        if active:
            blockers.append((foot, radius))
        pillar_records.append(dict(foot_plan=foot, blocker_radius_world=radius, active=active))
    assert len(pillar_records) == 19
    return blockers, pillar_records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Verify committed exports without changing them')
    parser.add_argument('--report', type=Path, help='Optional geometry validation JSON output')
    args = parser.parse_args()
    layout = json.loads(MANIFEST.read_text(encoding='utf-8'))
    measured = layout.get('measured_floor_outline_plan', layout['floor_outline_plan'])
    fire = layout['stations'][3]['foot_plan']
    supports = [regular_disc((0, 0), CENTRAL_RADIUS), regular_disc(fire, FIRE_RADIUS)]
    raw = union_exterior([measured, *supports])
    # Both C++ and the floor shader use these exact float32 vertices. Eight
    # decimal places roundtrip every coordinate at this world's magnitude.
    exported_value = lambda value: float32(round(value, 8) or 0.0)
    floor = [[exported_value(p[0]), exported_value(p[1])] for p in raw]
    validate_simple(floor)
    for p in measured:
        assert contains(p, floor) or boundary_clearance(p, floor) < .001
    dial_radius = 1102*490/512/2
    dial_margin = min(boundary_clearance((dial_radius*math.cos(i*math.pi/360),
                                         dial_radius*math.sin(i*math.pi/360)), floor) for i in range(720))
    assert dial_margin > 24
    assert contains(fire, floor) and boundary_clearance(fire, floor) > 100
    blockers, pillars = final_blockers(layout, floor)
    approaches = []
    for station in layout['stations']:
        p = station['approach_plan']
        edge_clearance = boundary_clearance(p, floor)
        solid_clearance = min(math.dist(p, center)-radius for center, radius in blockers)
        assert contains(p, floor) and edge_clearance >= 23.99
        assert solid_clearance >= 23.99
        approaches.append(dict(index=station['index'], id=station['id'],
                               floor_edge_clearance_world=edge_clearance,
                               blocker_surface_clearance_world=solid_clearance,
                               hero_radius_world=24))
    digest = packed_hash(floor)
    body = '\n'.join('        {%.8ff,%.8ff},' % tuple(p) for p in floor)
    exported = '''inline TConstArrayView<FVector2D> FloorOutline()
{
    // Generated by Scripts/prepare_lobby_floor_support.py. The measured outline
    // is preserved in Layout-Manifest.json; this single exterior also supports
    // the physical circular dial and living fire. Rendering and movement share
    // exactly the same float32 vertices, without runtime boolean composition.
    static const FVector2D Values[]={
%s
    };
    return MakeArrayView(Values);
}
''' % body
    text = HEADER.read_text(encoding='utf-8')
    header, replacements = re.subn(r'inline TConstArrayView<FVector2D> FloorOutline\(\).*?(?=inline double SegmentDistanceSquared)',
                                  lambda _: exported, text, count=1, flags=re.S)
    assert replacements == 1
    matches = re.findall(r'\{([-\d.]+)f,([-\d.]+)f\}', exported)
    assert [[float32(float(x)), float32(float(y))] for x, y in matches] == floor
    importer = (ROOT / 'Scripts/import_lobby_restart_art.py').read_text(encoding='utf-8')
    assert "points=layout['floor_outline_plan']" in importer and 'float2(%.8f,%.8f)' in importer
    assert all(float32(float('%.8f' % value)) == value for point in floor for value in point)
    report = dict(algorithm='Analytic polygon edge arrangement and single exterior stitching',
                  circle_vertices=VERTICES, exported_vertex_count=len(floor),
                  single_exterior=True, holes=0, self_intersections=0,
                  original_area_world_squared=signed_area(measured),
                  expanded_area_world_squared=signed_area(floor),
                  exported_float32_sha256=digest, header_manifest_shader_vertex_values_identical=True,
                  minimum_dial_perimeter_floor_margin_world=dial_margin,
                  fire_foot_floor_edge_clearance_world=boundary_clearance(fire, floor),
                  active_pillar_blockers=sum(p['active'] for p in pillars),
                  pillars=pillars, approaches=approaches)
    if args.check:
        assert layout['floor_outline_plan'] == floor and header == text
        assert layout['floor_construction']['exported_float32_sha256'] == digest
    else:
        layout['measured_floor_outline_plan'] = measured
        layout['floor_outline_plan'] = floor
        layout['floor_construction'] = dict(generator='Scripts/prepare_lobby_floor_support.py',
                                          algorithm=report['algorithm'],
                                          measured_outline_preserved=True,
                                          regular_polygon_vertices_per_disc=VERTICES,
                                          supports=[dict(id='PhysicalDial', center_plan=[0, 0], radius_world=CENTRAL_RADIUS),
                                                    dict(id='Campfire', center_plan=fire, radius_world=FIRE_RADIUS)],
                                          exported_vertex_count=len(floor),
                                          exported_coordinate_precision='float32; identical C++ and shader coordinates',
                                          exported_float32_sha256=digest)
        MANIFEST.write_text(json.dumps(layout, indent=2)+'\n', encoding='utf-8')
        HEADER.write_text(header, encoding='utf-8')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items() if k not in ('pillars', 'approaches')}))


if __name__ == '__main__':
    main()
