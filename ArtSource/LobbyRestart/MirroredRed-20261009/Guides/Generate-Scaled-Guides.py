"""Build coherent larger native construction guides from preserved source JSON.

This scales actual world geometry, then projects it at the unchanged camera
and native density. It never resizes or edits any raster artwork.
"""
from __future__ import annotations

from copy import deepcopy
import hashlib
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
SOURCE = ROOT / 'ArtSource/LobbyRestart/DimensionalPass/Guides'
OUTPUT = Path(__file__).resolve().parent
DENSITY = 2.34375
SPECS = {
    'Monument': ((160, 200), 1.55, (256, 312)),
    'Library': ((112, 128), 1.75, (200, 224)),
    'Equipment': ((144, 128), 1.55, (224, 200)),
    'Merchant': ((160, 144), 1.85, (296, 272)),
    'Chest': ((80, 64), 2., (160, 128)),
    'Portal': ((96, 160), 1.65, (160, 264)),
    'Canopy': ((168, 192), 2., (336, 384)),
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, value):
    path.write_text(json.dumps(value, indent=2, allow_nan=False) + '\n', encoding='utf-8')


def angle(a, b):
    return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))


def main():
    sources = {}
    index = {'schema': 'mirrored-red-scaled-native-guides-v1',
             'generator_sha256': digest(Path(__file__)),
             'camera_pitch_yaw_roll': [-50, -45, 0],
             'world_units_per_native_pixel': DENSITY, 'native_art_resized': False,
             'scope': 'Scaled mathematical construction data. Actual larger native renders and runtime placement require separate verification.',
             'families': []}
    for name, (old_canvas, factor, canvas) in SPECS.items():
        source = SOURCE / f'{name}-Projection{old_canvas[0]}x{old_canvas[1]}.json'
        sources[source] = digest(source)
        original = json.loads(source.read_text(encoding='utf-8-sig'))
        assert original['native_canvas'] == list(old_canvas)
        assert original['camera_pitch'] == -50 and original['camera_yaw'] == -45
        assert abs(original['shared_world_units_per_native_pixel'] - DENSITY) < 1e-12
        padding = [(canvas[i] - old_canvas[i] * factor) * .5 for i in range(2)]
        assert min(padding) >= -1e-10
        pivot = [original['ground_center_native'][i] * factor + padding[i] for i in range(2)]
        rows = original['world_to_screen_rows']

        def scaled(point):
            return [v * factor for v in point]

        def project(point):
            return [sum(row[j] * point[j] for j in range(3)) / DENSITY + pivot[i]
                    for i, row in enumerate(rows)]

        result = deepcopy(original)
        for field in ('guide_sha256', 'opaque_white_background', 'grayscale_only', 'pixel_grid_spacing',
                      'diagnostic_visibility_method', 'status', 'selected_for_production', 'review_note', 'construction_selected'):
            result.pop(field, None)
        result.update(name=name, schema='mirrored-red-scaled-native-construction-v1',
                      role='CONSTRUCTION JSON ONLY; never production/imported artwork',
                      native_canvas=list(canvas), source_native_canvas=list(old_canvas),
                      camera_pitch=-50, camera_yaw=-45, camera_roll=0,
                      source_guide=str(source), source_guide_sha256=sources[source],
                      source_guide_recorded_diagnostic_png_sha256=original.get('guide_sha256'),
                      source_world_scale=factor, canvas_padding_native=padding,
                      ground_center_world=scaled(original['ground_center_world']),
                      ground_center_native=pivot, ground_center_uv=[pivot[i] / canvas[i] for i in range(2)],
                      ground_center_note='Scaled true ground origin plus symmetric canvas padding; fixed native density and original camera retained.',
                      native_art_resized=False, diagnostic_image_generated=False,
                      acceptance_limit='Mathematical scaled geometry/trace validation only; no rendered-art or runtime acceptance claim.')
        if 'provisional_geometry_uniform_world_fit' in result:
            result['provisional_geometry_uniform_world_fit'] *= factor
        all_projected = []
        for component in result['components']:
            for field in ('world_center', 'world_size'):
                if field in component:
                    component[field] = scaled(component[field])
            component['world_vertices'] = [scaled(p) for p in component['world_vertices']]
            component['native_projected_vertices'] = [project(p) for p in component['world_vertices']]
            component['raster_vertices'] = [[round(v) for v in p] for p in component['native_projected_vertices']]
            all_projected.extend(component['native_projected_vertices'])
        max_error = 0.
        for trace in result['traces']:
            for field in ('world_start', 'world_end'):
                trace[field] = scaled(trace[field])
            trace['native_start'], trace['native_end'] = project(trace['world_start']), project(trace['world_end'])
            trace['raster_start'] = [round(v) for v in trace['native_start']]
            trace['raster_end'] = [round(v) for v in trace['native_end']]
            actual_angle = angle(trace['native_start'], trace['native_end'])
            source_angle = trace['analytic_angle_degrees']
            error = abs((actual_angle - source_angle + 180) % 360 - 180)
            assert error < 1e-8, (name, trace, error)
            max_error = max(max_error, error)
            trace['analytic_angle_degrees'] = actual_angle
            trace['raster_angle_degrees'] = angle(trace['raster_start'], trace['raster_end'])
            trace['raster_native_segment_length'] = math.dist(trace['raster_start'], trace['raster_end'])
            radians = math.radians(actual_angle)
            delta = [trace['raster_end'][i] - trace['raster_start'][i] for i in range(2)]
            trace['raster_transverse_endpoint_residual_pixels'] = abs(-math.sin(radians) * delta[0] + math.cos(radians) * delta[1])
            trace['raster_scope'] = 'Reprojected scaled mathematical edge only; actual native capture needs separate traces.'
        bounds = [min(p[0] for p in all_projected), min(p[1] for p in all_projected),
                  max(p[0] for p in all_projected), max(p[1] for p in all_projected)]
        assert bounds[0] > 0 and bounds[1] > 0 and bounds[2] < canvas[0] and bounds[3] < canvas[1]
        result['full_scaffold_native_bounds'] = bounds
        result['maximum_independently_rounded_endpoint_residual_native_pixels'] = max(
            t['raster_transverse_endpoint_residual_pixels'] for t in result['traces'])
        result['scaled_analytic_verification'] = dict(passed=True, trace_count=len(result['traces']),
                                                    maximum_axis_change_degrees=max_error,
                                                    complete_scaffold_inside_native_canvas=True,
                                                    fixed_density=DENSITY, ground_pivot_formula_verified=True)
        path = OUTPUT / f'{name}-Projection{canvas[0]}x{canvas[1]}.json'
        write(path, result)
        index['families'].append(dict(name=name, source=str(source), source_sha256=sources[source],
                                     world_scale=factor, native_canvas=list(canvas), padding_native=padding,
                                     ground_pivot_native=pivot, ground_pivot_uv=result['ground_center_uv'],
                                     path=str(path), sha256=digest(path), trace_count=len(result['traces']),
                                     complete_scaffold_inside_native_canvas=True))
    assert all(digest(path) == before for path, before in sources.items()), 'Original construction guide changed'
    index['historical_guides_unchanged'] = True
    index['trace_count'] = sum(f['trace_count'] for f in index['families'])
    write(OUTPUT / 'Scaled-Guide-Index.json', index)
    print(json.dumps(index, indent=2))


if __name__ == '__main__':
    main()
