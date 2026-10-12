"""Read actual source/native/render pixels; write trace evidence under Saved only.

Spec: {"assets":[{"id":"Monument","stages":{"source":{"image":"...",
"image_to_native":{"scale_xy":[0.1,0.1],"offset_xy":[0,0],
"provenance":"actual sampler manifest"},
"expected_sha256":"...","edges":[{"id":"base-front","axis":"world_x",
"visibility":"visible","rigid":true,"selection_note":"actual stone rim",
"method":"manual_endpoints","points":[[10,50],[80,0]],"uncertainty_px":0.5,
"manual_selection_verified":true}]},"native":{...},"render":{...}}}]}

pixel_mask_tls alternatively selects real pixels in roi [left,top,right,bottom]
using rgb_min/rgb_max and alpha_min. It fits their measured direction without
using the expected angle. A narrow, explicitly selected straight-edge ROI is
required; unrelated/curved/mixed pixels produce unverified quality results.
No automatic discovery or certification of every painted face is claimed.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import re
from pathlib import Path

from PIL import Image, ImageDraw

PROJECT = Path(__file__).resolve().parents[1]
SAVED = (PROJECT / 'Saved/Validation').resolve()
EXPECTED = {'world_x': -37.4537195564, 'world_y': 37.4537195564, 'world_z': 90.0}
STAGES = ('source', 'native', 'render')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def angular_distance(a, b):
    return abs((a-b+90) % 180-90)


def angle(a, b):
    return (math.degrees(math.atan2(b[1]-a[1], b[0]-a[0]))+90) % 180-90


def fit(points):
    cx = sum(p[0] for p in points)/len(points)
    cy = sum(p[1] for p in points)/len(points)
    xx = sum((p[0]-cx)**2 for p in points)
    yy = sum((p[1]-cy)**2 for p in points)
    xy = sum((p[0]-cx)*(p[1]-cy) for p in points)
    theta = .5*math.atan2(2*xy, xx-yy)
    dx, dy = math.cos(theta), math.sin(theta)
    along = [(p[0]-cx)*dx+(p[1]-cy)*dy for p in points]
    rms = math.sqrt(sum((-(p[0]-cx)*dy+(p[1]-cy)*dx)**2 for p in points)/len(points))
    return ([cx+min(along)*dx, cy+min(along)*dy],
            [cx+max(along)*dx, cy+max(along)*dy], rms)


def uncertainty_degrees(a, b, pixels):
    measured = angle(a, b)
    variants = []
    for ax in (-pixels, pixels):
        for ay in (-pixels, pixels):
            for bx in (-pixels, pixels):
                for by in (-pixels, pixels):
                    variants.append(angular_distance(angle((a[0]+ax, a[1]+ay),
                                                         (b[0]+bx, b[1]+by)), measured))
    return max(variants)


def measure_edge(image, spec, stage, native_transform):
    out = {'id': spec.get('id'), 'axis': spec.get('axis'),
           'status': 'unverified', 'selection_note': spec.get('selection_note', ''),
           'method': spec.get('method'), 'visibility': spec.get('visibility', 'unverified')}
    if spec.get('rigid') is not True or spec.get('axis') not in EXPECTED:
        out.update(status='excluded', reason='Organic/rotated/unclassified contour; no orthogonal claim.')
        return out
    if spec.get('visibility') != 'visible' or not spec.get('selection_note'):
        out['reason'] = 'Selected structural edge is hidden or its actual pixel selection is not documented.'
        return out
    points = []
    method = spec.get('method')
    if method == 'manual_endpoints':
        if spec.get('manual_selection_verified') is not True:
            out['reason'] = 'Manual corners require an explicit human selection verification.'
            return out
        points = spec.get('points', [])
        if len(points) != 2:
            out['reason'] = 'Exactly two visible actual image endpoints are required.'
            return out
    elif method in ('pixel_mask_tls', 'alpha_outline_tls'):
        roi = spec.get('roi', [])
        if len(roi) != 4 or (method == 'pixel_mask_tls' and (not spec.get('rgb_min') or not spec.get('rgb_max'))):
            out['reason'] = 'Pixel fit requires explicit narrow ROI and RGB selection ranges.'
            return out
        left, top, right, bottom = map(int, roi)
        if not (0 <= left < right <= image.width and 0 <= top < bottom <= image.height):
            out['reason'] = 'Pixel selection ROI is outside the actual image.'
            return out
        lo, hi = spec.get('rgb_min', [0, 0, 0]), spec.get('rgb_max', [255, 255, 255])
        pixels = image.load()
        selected = []
        for y in range(top, bottom):
            for x in range(left, right):
                rgba = pixels[x, y]
                corridor = spec.get('corridor')
                if corridor and abs((y+.5)-(corridor['y_at_x0']+corridor['slope']*((x+.5)-corridor['x0']))) > corridor['half_width_y_pixels']:
                    continue
                if rgba[3] >= spec.get('alpha_min', 128) and all(lo[i] <= rgba[i] <= hi[i] for i in range(3)):
                    selected.append((x+.5, y+.5))
        if method == 'alpha_outline_tls':
            boundary = spec.get('boundary', 'upper')
            if boundary not in ('upper', 'lower', 'left', 'right'):
                out['reason'] = 'Alpha boundary must be upper/lower/left/right.'
                return out
            groups = {}
            horizontal = boundary in ('upper', 'lower')
            for p in selected:
                key = p[0] if horizontal else p[1]
                groups.setdefault(key, []).append(p)
            component = 1 if horizontal else 0
            choose = min if boundary in ('upper', 'left') else max
            points = [choose(group, key=lambda p: p[component]) for group in groups.values()]
            out['alpha_outline_boundary'] = boundary
        else:
            points = selected
        out.update(selection_roi=roi, rgb_min=lo, rgb_max=hi, alpha_min=spec.get('alpha_min', 128))
        if spec.get('corridor'): out['manual_corridor'] = spec['corridor']
        if len(points) < 10:
            out['reason'] = 'Fewer than ten selected actual edge pixels; do not infer an angle.'
            return out
    else:
        out['reason'] = 'Unsupported measurement method.'
        return out
    if any(not (0 <= p[0] < image.width and 0 <= p[1] < image.height) for p in points):
        out['reason'] = 'Endpoint is outside the actual image.'
        return out
    if method == 'manual_endpoints':
        samples = [list(image.getpixel((min(image.width-1, int(p[0])), min(image.height-1, int(p[1]))))) for p in points]
        out['actual_endpoint_rgba_samples'] = samples
        if any(p[3] < spec.get('alpha_min', 128) for p in samples):
            out['reason'] = 'Manual corner falls on transparent/low-alpha pixels; visibility not established.'
            return out
    a, b, rms = fit(points)
    length = math.dist(a, b)
    out.update(actual_points=points if method == 'manual_endpoints' else None,
               selected_pixel_count=len(points), fitted_endpoints=[a, b],
               selected_actual_pixels=points if method != 'manual_endpoints' else None,
               span_pixels=length, perpendicular_rms_pixels=rms)
    if length < spec.get('minimum_span_pixels', 20) or rms > spec.get('maximum_perpendicular_rms_pixels', 2):
        out['reason'] = 'Short/nonstraight/mixed pixel selection; actual structural direction remains unverified.'
        return out
    u = float(spec.get('uncertainty_px', .5 if stage == 'native' else 1.0))
    if u < .5:
        out['reason'] = 'Endpoint uncertainty must retain at least half-pixel sampling uncertainty.'
        return out
    measured, target = angle(a, b), EXPECTED[spec['axis']]
    out.update(measured_image_angle_degrees=measured, expected_angle_degrees=target,
               raw_image_angular_error_degrees=angular_distance(measured, target),
               endpoint_uncertainty_image_pixels=u,
               image_angular_uncertainty_degrees=uncertainty_degrees(a, b, u))
    if stage == 'native':
        scale, offset = [1.0, 1.0], [0.0, 0.0]
    elif not native_transform or not native_transform.get('provenance'):
        out['reason'] = 'Actual image-to-native sampler/render transform is missing; requested canvas dimensions are not proof.'
        return out
    else:
        scale, offset = native_transform.get('scale_xy', []), native_transform.get('offset_xy', [0.0, 0.0])
    if len(scale) != 2 or len(offset) != 2 or any(not math.isfinite(v) or v <= 0 for v in scale):
        out['reason'] = 'Image-to-native scale must contain two finite positive actual values.'
        return out
    if not math.isclose(scale[0], scale[1], rel_tol=1e-9, abs_tol=1e-12):
        out.update(status='fail', image_to_native_scale_xy=scale,
                   reason='Unequal image-to-native axis scales would deskew an aspect-stretched source or render. Original-camera pixel-edge compliance requires an isotropic transform.')
        return out
    na = [a[i]*scale[i]+offset[i] for i in range(2)]
    nb = [b[i]*scale[i]+offset[i] for i in range(2)]
    native_length = math.dist(na, nb)
    native_angle = angle(na, nb)
    residual = angular_distance(native_angle, target)
    transverse = native_length*abs(math.sin(math.radians(residual)))
    out.update(image_to_native_scale_xy=scale, image_to_native_offset_xy=offset,
               actual_native_endpoints=[na, nb], native_span_pixels=native_length,
               measured_native_angle_degrees=native_angle, native_angular_error_degrees=residual,
               transverse_endpoint_residual_native_pixels=transverse,
               endpoint_uncertainty_native_pixels_xy=[u*s for s in scale],
               native_angular_uncertainty_degrees=uncertainty_degrees(na, nb, u*max(scale)),
               strict_native_pixel_limit=1.0,
               uncertainty_note='Reported separately. Uncertainty never expands the one-native-pixel acceptance limit.')
    if native_length < spec.get('minimum_native_span_pixels', 20):
        out['reason'] = 'Native edge is too short for this structural check; do not certify it using a wide angular allowance.'
    elif transverse <= 1.0:
        out.update(status='pass', reason='Measured transverse residual is at most one actual native pixel; uncertainty remains separately reported.')
    else:
        out.update(status='fail', reason='Measured transverse residual exceeds one actual native pixel; no uncertainty-expanded pass.')
    return out


def saved_target(value):
    path = Path(value).resolve()
    if not path.is_relative_to(SAVED):
        raise ValueError('Evidence output must remain under project Saved/Validation.')
    return path


def audit(spec, annotation_dir=None, mesh_render_only=False):
    stages = ('render',) if mesh_render_only else STAGES
    result = {'schema': 'dimensional-sprite-pixel-traces-v1', 'passed': False,
              'scope': 'Selected visible rigid actual pixel edges, independently measured in source, native and rendered images. No plane-only, every-face, organic or occlusion-certification claim.',
              'camera_basis_expected': EXPECTED,
              'criterion': 'L_native*abs(sin(measured native angle minus expected camera axis)) <=1 native pixel. Actual stage-to-native transform required; no assumed requested sampler size.',
              'transform_scope': 'Only isotropic image-to-native scale is accepted; inverse anisotropic scaling must not hide a stretched sprite or rendered ground angle.',
              'uncertainty_scope': 'Endpoint and native sampling uncertainty are reported separately and do not enlarge the one-pixel threshold; short/hidden/curved edges remain unverified.',
              'engine_criterion_separate': 'Actual camera/mesh projection keeps its0.05-degree engine criterion.', 'assets': []}
    result['required_stages'] = list(stages)
    if mesh_render_only:
        result.update(schema='dimensional-fixed-mesh-render-pixels-v1',
                      scope='Selected visible rigid actual render pixels of fixed-guide world meshes only. Guide/source/core vertex consistency and actual engine camera/mesh proof are separate required evidence; no invented source/native painting stages or full appearance/occlusion acceptance.')
    for asset in spec.get('assets', []):
        if not re.fullmatch(r'[A-Za-z0-9_-]+', str(asset.get('id', ''))):
            raise ValueError('Asset IDs must be simple names, not output paths.')
        item = {'id': asset.get('id'), 'status': 'unverified', 'stages': {}}
        if mesh_render_only:
            geometry = asset.get('mesh_render_geometry', {})
            if asset.get('geometry_kind') != 'fixed_guide_world_mesh' or not geometry.get('provenance'):
                item.update(status='unverified', reason='Explicit fixed-guide world-mesh role and actual camera/density provenance are required.')
                result['assets'].append(item)
                continue
            density = geometry.get('world_units_per_native_pixel', 0)
            width = geometry.get('camera_orthographic_width', 0)
            viewport = geometry.get('viewport_width_pixels', 0)
            if not all(isinstance(v, (int, float)) and math.isfinite(v) and v > 0 for v in (density, width, viewport)):
                item.update(status='unverified', reason='Actual positive camera width, viewport width and native surface density are required.')
                result['assets'].append(item)
                continue
            expected = width/(viewport*density)
            scales = asset.get('stages', {}).get('render', {}).get('image_to_native', {}).get('scale_xy', [])
            if len(scales) != 2 or any(not math.isclose(s, expected, rel_tol=1e-9, abs_tol=1e-12) for s in scales):
                item.update(status='fail', reason='Rendered pixel-to-native scale disagrees with the recorded actual camera, viewport and native surface density.')
                result['assets'].append(item)
                continue
            item['mesh_render_geometry'] = geometry
        for stage in stages:
            stage_spec = asset.get('stages', {}).get(stage)
            if not stage_spec:
                item['stages'][stage] = {'status': 'unverified', 'reason': 'Actual stage image and traces are missing.'}
                continue
            path = Path(stage_spec['image'])
            if not path.is_absolute():
                path = PROJECT/path
            path = path.resolve()
            data = {'image': str(path), 'status': 'unverified', 'edges': []}
            item['stages'][stage] = data
            if not path.is_file():
                data['reason'] = 'Actual image is missing.'
                continue
            data['sha256'] = sha(path)
            if data['sha256'] != stage_spec.get('expected_sha256'):
                data['reason'] = 'Exact selected image identity is absent or has changed.'
                continue
            with Image.open(path) as original:
                image = original.convert('RGBA')
            data['dimensions'] = list(image.size)
            data['image_to_native_transform'] = stage_spec.get('image_to_native')
            edges = [measure_edge(image, e, stage, stage_spec.get('image_to_native')) for e in stage_spec.get('edges', [])]
            data['edges'] = edges
            axes = {e['axis'] for e in edges if e['status'] == 'pass'}
            required = set(EXPECTED)
            data['required_axes'] = sorted(required)
            data['verified_axes'] = sorted(axes)
            data['status'] = 'fail' if any(e['status'] == 'fail' for e in edges) else ('pass' if required <= axes and edges else 'unverified')
            if annotation_dir:
                annotated = image.copy();draw = ImageDraw.Draw(annotated)
                for edge in edges:
                    if 'fitted_endpoints' not in edge:
                        continue
                    color = {'pass': '#46e08a', 'fail': '#ff5d5d', 'unverified': '#ffdc68'}[edge['status']]
                    a, b = edge['fitted_endpoints'];draw.line([tuple(a), tuple(b)], fill=color, width=2)
                    for x, y in (a, b): draw.ellipse((x-3, y-3, x+3, y+3), outline=color, width=1)
                    draw.text((a[0]+4, a[1]+4), str(edge['id']), fill=color)
                target = annotation_dir/f'{asset["id"]}-{stage}-TraceOverlay.png'
                if target.exists(): raise ValueError(f'Preserve existing evidence: {target}')
                annotated.save(target);data['diagnostic_annotation'] = str(target)
                data['annotation_note'] = 'Diagnostic copy only; source image remains byte-identical.'
        states = [s['status'] for s in item['stages'].values()]
        item['status'] = 'fail' if 'fail' in states else ('pass' if states == ['pass']*len(stages) else 'unverified')
        result['assets'].append(item)
    result['passed'] = bool(result['assets']) and all(a['status'] == 'pass' for a in result['assets'])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--spec', required=True, type=Path)
    parser.add_argument('--output', required=True)
    parser.add_argument('--annotated-dir')
    parser.add_argument('--mesh-render-only', action='store_true',
                        help='Measure actual fixed-guide world-mesh render pixels only; does not certify guide/code/engine geometry or fabricate painting stages.')
    args = parser.parse_args()
    output = saved_target(args.output)
    if output.exists(): raise ValueError(f'Preserve existing evidence: {output}')
    annotation = saved_target(args.annotated_dir) if args.annotated_dir else None
    if annotation: annotation.mkdir(parents=True, exist_ok=True)
    result = audit(json.loads(args.spec.read_text(encoding='utf-8-sig')), annotation, args.mesh_render_only)
    result['spec'] = {'path': str(args.spec.resolve()), 'sha256': sha(args.spec)}
    result['script'] = {'path': str(Path(__file__).resolve()), 'sha256': sha(Path(__file__))}
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
    print(json.dumps({'passed': result['passed'], 'assets': [{'id': a['id'], 'status': a['status']} for a in result['assets']], 'output': str(output)}))
    return 0 if result['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
