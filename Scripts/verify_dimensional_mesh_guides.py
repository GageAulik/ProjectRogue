"""Read-only actual mesh-bounds / guide validation; output is Saved evidence.

Example:
  python Scripts/verify_dimensional_mesh_guides.py --run-log Saved/.../Run.log \
    --review-report Saved/.../User/Saved/Validation/LobbyRestart/.../Report.json

Every requested family and every rigid guide box must be present in each logged
construction batch. Native alpha silhouettes and decorative approximations are
never structural evidence. Camera proof is read separately from Report.json.
Source hashes describe files at validation time, not proof of build provenance.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import re
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
SAVED = PROJECT / 'Saved'
GUIDES = PROJECT / 'ArtSource/LobbyRestart/DimensionalPass/Guides'
FAMILIES = ('Monument', 'Library', 'Equipment', 'Merchant', 'Chest', 'Portal','Canopy')
EXPECTED_SERVICE = dict(Monument='Quests', Library='BlessingAltar', Equipment='TalentShrine',
                        Merchant='Forge', Chest='Armory', Portal='DescentGate',Canopy='Dealer')
SOURCE_FILES = [PROJECT / 'Source/ProjectRogue/RogueDimensionalLobbyProps.h',
                PROJECT / 'Source/ProjectRogue/RogueDimensionalMonument.h',
                PROJECT / 'Source/ProjectRogue/RogueDimensionalCanopy.h',
                PROJECT / 'Source/ProjectRogue/RogueLobbyRestartScenery.cpp']
ANGLE = math.degrees(math.atan(math.sin(math.radians(50))))
NUMBER = r'[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?'
VECTOR = rf'X=({NUMBER})\s+Y=({NUMBER})\s+Z=({NUMBER})'
CORE = re.compile(r'DimensionalGuideCore family=(\S+) component=(.*?) mesh_group=(\S+) '
                  rf'first_vertex=(\d+) vertex_count=(\d+) bounds_min={VECTOR} '
                  rf'bounds_max={VECTOR} actual_center={VECTOR} actual_size={VECTOR}')
SETUP = re.compile(rf'DimensionalLobbyGeometry family=(\S+) service=(\S+) foot={VECTOR} '
                   rf'guide_scale=({NUMBER}) vertices=(\d+)')

# Exclusions name actual approved placeholder records, not broad role keywords.
# New unclassified guide components fail until explicitly reviewed here.
DECORATIVE = {
    'Library': {f'Shelf{level}BookCluster{i}' for level in range(1, 4) for i in range(5)},
    'Equipment': {f'HangingEquipmentVolume{i}' for i in range(4)} |
                 {f'CounterShieldVolume{i}' for i in range(3)},
    'Canopy': {f'CanopyAttachmentCord{i}' for i in range(4)},
}
NON_BOX_STRUCTURAL = {'Merchant': {'PitchedClothRoof'},
                      'Canopy':{'CanopyClothLoft','CanopyRearCurtain','CanopyFrontValance'}}


def digest(path):
    return {'path': str(path.resolve()), 'sha256': hashlib.sha256(path.read_bytes()).hexdigest()}


def finite_vector(value):
    return (isinstance(value, (list, tuple)) and len(value) == 3 and
            all(isinstance(v, (int, float)) and math.isfinite(v) for v in value))


def maximum_delta(a, b):
    return max(abs(x - y) for x, y in zip(a, b))


def load_guides(names, directory):
    result, inputs, problems = {}, {}, []
    for name in names:
        found = list(directory.glob(name + '-Projection*.json'))
        if len(found) != 1:
            problems.append(f'{name}: expected one guide JSON, found {len(found)}')
            continue
        path = found[0]
        data = json.loads(path.read_text(encoding='utf-8-sig'))
        inputs[name + '_guide_json'] = digest(path)
        png = path.with_suffix('.png')
        if not png.is_file():
            problems.append(f'{name}: guide PNG missing')
        else:
            inputs[name + '_guide_png'] = digest(png)
            if data.get('guide_sha256') != inputs[name + '_guide_png']['sha256']:
                problems.append(f'{name}: guide PNG hash disagrees with guide JSON')
        fit = data.get('provisional_geometry_uniform_world_fit', 1.)
        if not isinstance(fit, (int, float)) or not math.isfinite(fit) or fit <= 0:
            problems.append(f'{name}: invalid guide uniform fit')
        if (data.get('camera_pitch'), data.get('camera_yaw')) != (-50, -45):
            problems.append(f'{name}: guide camera differs from retained camera')
        if not math.isclose(data.get('shared_world_units_per_native_pixel', 0), 2.34375, abs_tol=1e-8):
            problems.append(f'{name}: guide native density differs')
        boxes, excluded = {}, []
        for component in data.get('components', []):
            label = component['name']
            if label in DECORATIVE.get(name, set()):
                excluded.append({'name': label, 'scope': 'Decorative volume placeholder; actual contents are not required to be cuboids'})
                continue
            if label in NON_BOX_STRUCTURAL.get(name, set()):
                excluded.append({'name': label, 'scope': 'Non-box roof/organic cloth construction surface; NOT certified by rigid box bounds or orthogonal contour checks. Actual structural mesh edges remain separately scoped; cloth, ivy and full roof coverage are not asserted'})
                continue
            vertices = component.get('world_vertices', [])
            if len(vertices) != 8 or not all(finite_vector(v) for v in vertices):
                problems.append(f'{name}/{label}: unclassified non-box/invalid guide geometry')
                continue
            lo = [min(v[i] for v in vertices) for i in range(3)]
            hi = [max(v[i] for v in vertices) for i in range(3)]
            corners = {tuple(round(v[i], 8) for i in range(3)) for v in vertices}
            expected = {tuple(round(v, 8) for v in (x, y, z))
                        for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])}
            if corners != expected:
                problems.append(f'{name}/{label}: eight guide vertices are not an axis-aligned box')
            if label in boxes:
                problems.append(f'{name}/{label}: duplicate guide name')
            boxes[label] = {'bounds_min': lo, 'bounds_max': hi,
                            'center': [(a+b)/2 for a,b in zip(lo,hi)],
                            'size': [b-a for a,b in zip(lo,hi)]}
        if not boxes:
            problems.append(f'{name}: no rigid core boxes')
        result[name] = {'fit': fit, 'fit_note': 'world_vertices already contain this guide fit; do not apply it twice',
                        'boxes': boxes, 'excluded_from_box_bounds': excluded,
                        'world_to_screen_rows': data.get('world_to_screen_rows')}
    return result, inputs, problems


def parse_runtime(log, requested):
    pending, batches, problems, unrequested = {}, {name: [] for name in requested}, [], set()
    for line_number, line in enumerate(log.splitlines(), 1):
        if 'DimensionalGuideCore family=' in line:
            match = CORE.search(line)
            if not match:
                problems.append(f'Line {line_number}: malformed actual core record')
                continue
            groups = match.groups()
            family = groups[0].removeprefix('Dimensional')
            if family not in requested:
                unrequested.add(groups[0])
                continue
            vectors = [[float(n) for n in groups[i:i+3]] for i in (5, 8, 11, 14)]
            record = dict(name=groups[1], mesh_group=groups[2], first_vertex=int(groups[3]),
                          vertex_count=int(groups[4]), bounds_min=vectors[0], bounds_max=vectors[1],
                          center=vectors[2], size=vectors[3], log_line=line_number)
            pending.setdefault(family, []).append(record)
        elif 'DimensionalLobbyGeometry family=' in line:
            match = SETUP.search(line)
            if not match:
                problems.append(f'Line {line_number}: malformed family/ground-foot record')
                continue
            groups = match.groups()
            family = groups[0].removeprefix('Dimensional')
            if family not in requested:
                unrequested.add(groups[0])
                continue
            batches[family].append({'foot': [float(v) for v in groups[2:5]],
                                    'fit': float(groups[5]), 'service': groups[1],
                                    'emitted_vertices': int(groups[6]), 'setup_log_line': line_number,
                                    'cores': pending.pop(family, [])})
    for name, records in pending.items():
        problems.append(f'{name}: {len(records)} core records lack the closing family/foot record')
    return batches, problems, sorted(unrequested)


def verify_batches(guides, batches, tolerance):
    results, problems = {}, []
    for name, guide in guides.items():
        results[name] = {'expected_rigid_core_count': len(guide['boxes']), 'guide_fit': guide['fit'],
                         'excluded_from_box_bounds': guide['excluded_from_box_bounds'], 'batches': []}
        if not batches[name]:
            problems.append(f'{name}: no completed actual construction batch')
        for batch_index, batch in enumerate(batches[name]):
            failures, comparisons = [], []
            actual = {}
            for core in batch['cores']:
                if core['name'] in actual:
                    failures.append('Duplicate actual core: ' + core['name'])
                actual[core['name']] = core
            missing = sorted(set(guide['boxes']) - set(actual))
            unexpected = sorted(set(actual) - set(guide['boxes']))
            if missing: failures.append('Missing required guide cores: ' + ', '.join(missing))
            if unexpected: failures.append('Unexpected/unclassified core records: ' + ', '.join(unexpected))
            if batch['service'] != EXPECTED_SERVICE[name]:
                failures.append('Stable service ID disagrees with family contract')
            if abs(batch['fit'] - guide['fit']) > 1e-7:
                failures.append('Actual uniform guide fit differs')
            if not finite_vector(batch['foot']):
                failures.append('Invalid actual ground foot')
            for label, expected in guide['boxes'].items():
                if label not in actual: continue
                core = actual[label]
                expected_world = {key: [v + batch['foot'][i] for i,v in enumerate(expected[key])]
                                  for key in ('bounds_min', 'bounds_max', 'center')}
                expected_world['size'] = expected['size']
                valid = all(finite_vector(core[k]) for k in expected_world)
                deltas = {key: maximum_delta(core[key], value) if valid else None for key,value in expected_world.items()}
                maximum = max(deltas.values()) if valid else None
                consistency = maximum_delta(core['center'], [(a+b)/2 for a,b in zip(core['bounds_min'],core['bounds_max'])]) if valid else None
                size_consistency = maximum_delta(core['size'], [b-a for a,b in zip(core['bounds_min'],core['bounds_max'])]) if valid else None
                passed = (valid and maximum <= tolerance and consistency <= tolerance and
                          size_consistency <= tolerance and core['vertex_count'] == 24 and core['first_vertex'] >= 0 and
                          all(v > 0 for v in core['size']))
                if not passed: failures.append(f'{label}: invalid/mismatched actual bounds or vertex metadata')
                comparisons.append({'name': label, 'passed': passed, 'expected_world': expected_world,
                                    'actual': core, 'axis_maximum_deltas_world_units': deltas,
                                    'maximum_delta_world_units': maximum,
                                    'bounds_center_consistency_world_units': consistency,
                                    'bounds_size_consistency_world_units': size_consistency})
            results[name]['batches'].append({'batch_index': batch_index, 'passed': not failures,
                                             'ground_foot_from_actual_runtime': batch['foot'],
                                             'service': batch['service'], 'setup_log_line': batch['setup_log_line'],
                                             'missing': missing, 'unexpected': unexpected,
                                             'comparisons': comparisons, 'failures': failures})
            problems.extend(f'{name} batch {batch_index}: {failure}' for failure in failures)
    return results, problems


def angle_error(actual, expected):
    return abs((actual - expected + 180) % 360 - 180)


def camera_check(report, requested):
    evidence = report.get('camera_angle_evidence', {})
    problems, rays, mesh_results = [], [], {}
    rotation = evidence.get('active_camera_rotation_pitch_yaw_roll')
    config = (evidence.get('projection_mode') == 'Orthographic' and finite_vector(rotation) and
              maximum_delta(rotation, [-50, -45, 0]) <= .05 and
              abs(evidence.get('active_camera_orthographic_width', 0) - 1500) <= .01 and
              abs(evidence.get('active_camera_aspect_ratio', 0) - 16/9) <= .0001 and
              evidence.get('active_camera_constrains_aspect_ratio') is True)
    if not config: problems.append('Actual Report.json camera is missing or differs from -50/-45, ortho1500, constrained16:9')
    origin = evidence.get('origin_screen_pixels', [])
    for axis, expected_angle in [('WorldX', -ANGLE), ('WorldY', ANGLE), ('WorldZ', -90.)]:
        found = [r for r in evidence.get('rays', []) if r.get('axis') == axis]
        if len(found) != 1:
            problems.append(axis + ': missing or duplicate actual camera ray')
            continue
        ray = found[0]
        end = ray.get('endpoint_screen_pixels', [])
        valid = (len(origin) == len(end) == 2 and all(isinstance(v,(int,float)) and math.isfinite(v) for v in origin+end))
        delta = [b-a for a,b in zip(origin,end)] if valid else []
        actual_angle = math.degrees(math.atan2(delta[1],delta[0])) if valid and math.hypot(*delta)>1 else None
        error = angle_error(actual_angle,expected_angle) if actual_angle is not None else None
        passed = error is not None and error <= .05 and ray.get('projected') is True
        if not passed: problems.append(axis + ': actual projected ray fails retained camera axis')
        rays.append({'axis':axis, 'passed':passed, 'actual_angle_from_screen_endpoints':actual_angle,
                     'expected_angle':expected_angle, 'absolute_error_degrees':error})
    traces = evidence.get('produced_mesh_edge_projection', {}).get('traces', [])
    for name in requested:
        actual = [t for t in traces if 'LobbyDimensionalGeometry' in t.get('component_tags', []) and
                  any(tag.startswith('Dimensional'+name) for tag in t.get('component_tags', []))]
        axes, invalid = set(), []
        for trace in actual:
            start, end = trace.get('start_screen_pixels', []), trace.get('end_screen_pixels', [])
            world_start, world_end = trace.get('start_world', []), trace.get('end_world', [])
            axis = trace.get('axis')
            valid = (axis in ('WorldX','WorldY','WorldZ') and len(start)==len(end)==2 and
                     all(isinstance(v,(int,float)) and math.isfinite(v) for v in start+end) and
                     finite_vector(world_start) and finite_vector(world_end))
            if not valid:
                invalid.append('Malformed actual mesh trace')
                continue
            delta = [b-a for a,b in zip(world_start,world_end)]
            dominant = ('WorldX','WorldY','WorldZ').index(axis)
            if abs(delta[dominant]) < 20 or any(abs(v)>.001 for i,v in enumerate(delta) if i!=dominant):
                invalid.append('Trace is not a long actual world-axis edge')
                continue
            screen_delta = [b-a for a,b in zip(start,end)]
            if math.hypot(*screen_delta)<1:
                invalid.append('Actual mesh edge has no usable screen projection')
                continue
            angle = math.degrees(math.atan2(screen_delta[1],screen_delta[0]))
            expected_angle = {'WorldX':-ANGLE,'WorldY':ANGLE,'WorldZ':-90.}[axis]
            if delta[dominant]<0: expected_angle += 180
            if angle_error(angle,expected_angle)>.05 or trace.get('projected') is not True:
                invalid.append('Actual mesh screen endpoints fail fixed camera projection')
            else: axes.add(axis)
        missing = sorted({'WorldX','WorldY','WorldZ'}-axes)
        if missing: problems.append(name + ': actual Report.json lacks sampled mesh axis witnesses ' + ', '.join(missing))
        if invalid: problems.append(name + ': invalid actual sampled mesh traces')
        mesh_results[name] = {'passed':not missing and not invalid, 'actual_trace_count':len(actual),
                              'sampled_axes':sorted(axes), 'missing_axes':missing, 'failures':invalid}
    return {'passed':not problems, 'actual_camera_configuration_passed':config,
            'ray_checks':rays, 'sampled_family_mesh_projection':mesh_results,
            'tolerance_degrees':.05, 'failures':problems,
            'scope':'Actual camera rays plus sampled produced mesh edges. Does not certify every core edge, visibility, texture pixels, full roof corner coverage, gameplay or visual acceptance.'}


def verify(run_log, review_report, names, guide_dir, tolerance):
    record = {'verification_version':'actual_core_bounds_v1', 'passed':False,
              'requested_families':list(names), 'required_complete_coverage':True,
              'tolerance_world_units':tolerance, 'input_hashes':{}, 'failures':[],
              'scope':'Rigid guide box bounds recorded from actual emitted vertices, plus separately sourced actual camera/mesh projection. Decoration, alpha bounds, final material grade, visibility and user visual acceptance are outside this check.',
              'coordinate_scope':'Core log positions are Arena-local world-basis geometry. Comparison adds logged ground-foot translation; this does not independently certify the service placement or an actor transform.',
              'source_provenance_limit':'Source hashes are current files at validation time; build provenance must be established by the separate build/run record.'}
    try:
        guides, guide_inputs, problems = load_guides(names, guide_dir)
        record['input_hashes'].update(guide_inputs)
        record['failures'].extend(problems)
        record['input_hashes']['actual_run_log'] = digest(run_log)
        record['input_hashes']['actual_review_report'] = digest(review_report)
        record['input_hashes']['verifier_source'] = digest(Path(__file__))
        for source in SOURCE_FILES:
            if not source.is_file(): record['failures'].append('Current geometry source missing: ' + str(source))
            else: record['input_hashes'][source.name] = digest(source)
        batches, parse_problems, unrequested = parse_runtime(run_log.read_text(encoding='utf-8-sig',errors='replace'), names)
        family_results, bounds_problems = verify_batches(guides,batches,tolerance)
        record.update(families=family_results, unrequested_logged_families=unrequested,
                      mesh_bounds_passed=not problems and not parse_problems and not bounds_problems)
        record['failures'].extend(parse_problems+bounds_problems)
        report = json.loads(review_report.read_text(encoding='utf-8-sig'))
        record['actual_camera_projection'] = camera_check(report,names)
        record['failures'].extend(record['actual_camera_projection']['failures'])
        record['review_report_stated_passed'] = report.get('passed')
        record['review_report_scope'] = report.get('review_scope')
        # The broad review pass is recorded, not substituted for independent geometry checks.
        record['passed'] = not record['failures']
    except (OSError, ValueError, TypeError, KeyError, IndexError) as error:
        record['failures'].append(f'Input/record error: {type(error).__name__}: {error}')
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--run-log', required=True, type=Path)
    parser.add_argument('--review-report', required=True, type=Path)
    parser.add_argument('--families', nargs='+', choices=FAMILIES, default=list(FAMILIES))
    parser.add_argument('--guide-dir', type=Path, default=GUIDES)
    parser.add_argument('--tolerance', type=float, default=.01)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    if not math.isfinite(args.tolerance) or not 0 < args.tolerance <= .01:
        parser.error('Bounds tolerance must be positive and at most .01 world units')
    names = list(dict.fromkeys(args.families))
    output = args.output or SAVED/'Validation/DimensionalPass-20261009/MeshGuides'/args.run_log.parent.name/'Mesh-Guide-Validation.json'
    output = output.resolve()
    if not output.is_relative_to(SAVED.resolve()) or output.suffix.lower() != '.json':
        parser.error('Evidence output must be a JSON file inside ProjectRogue/Saved')
    record = verify(args.run_log,args.review_report,names,args.guide_dir,args.tolerance)
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_text(json.dumps(record,indent=2,allow_nan=False)+'\n',encoding='utf-8')
    print(json.dumps({'passed':record['passed'], 'requested_families':names,
                      'failure_count':len(record['failures']), 'output':str(output)},indent=2))
    raise SystemExit(0 if record['passed'] else 1)


if __name__ == '__main__':
    main()
