"""Calibrate freshly measured original-style sprites without changing raster bytes.

The historical calibration module supplies the established affine arithmetic,
but none of its old asset specifications or measured endpoints are used. Input
is this revision's reviewed Source-Measurements.json. Review output is SVG/HTML
over the original PNGs; it is not an engine screenshot or a production raster.
Use --write-header only after reviewing all seven new asset measurements.
"""
from __future__ import annotations

import argparse
import hashlib
import html
import json
import math
from pathlib import Path

import build_arcade_sprite_calibration as arithmetic

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'ArtSource/LobbyRestart/OriginalStyle-20261010'
MEASUREMENTS = OUT / 'Source-Measurements.json'
EXPECTED = {'Monument': (8, 200), 'Library': (6, 70), 'Equipment': (2, 200),
            'Merchant': (4, 140), 'Chest': (1, 62), 'Portal': (0, 124), 'Canopy': (7, 214)}
TARGET = math.sin(math.radians(50))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def svg_review(entry, corrected):
    sw, sh = entry['source_canvas']
    w, h = entry['logical_canvas'] if corrected else (sw, sh)
    f = entry['forward_affine']
    native_scale = entry['logical_canvas'][0] / sw
    transform = (f'matrix({native_scale} {native_scale*f["k"]} 0 '
                 f'{native_scale*f["s"]} 0 {-native_scale*f["min_y"]})') if corrected else ''
    image_path = '../' + Path(entry['source_file']).relative_to(OUT.relative_to(ROOT)).as_posix()
    thickness = max(w / 400, .6)
    pieces = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',
              '<rect width="100%" height="100%" fill="#141b24"/>',
              f'<image href="{html.escape(image_path)}" width="{sw}" height="{sh}" transform="{transform}" style="image-rendering:pixelated"/>']
    for index, trace in enumerate(entry['trace_measurements'], 1):
        a, b = trace['points_logical' if corrected else 'points_source']
        color = '#ffd16a' if trace['fit'] else '#57dec8' if trace['after_within_one_logical_pixel'] else '#ff7373'
        pieces += [f'<line x1="{a[0]}" y1="{a[1]}" x2="{b[0]}" y2="{b[1]}" stroke="{color}" stroke-width="{thickness}"/>',
                   f'<circle cx="{a[0]}" cy="{a[1]}" r="{thickness*1.6}" fill="{color}"/>',
                   f'<circle cx="{b[0]}" cy="{b[1]}" r="{thickness*1.6}" fill="{color}"/>',
                   f'<text x="{a[0]+thickness*2}" y="{a[1]-thickness*2}" font-family="sans-serif" font-size="{w/36}" fill="{color}">{index}</text>']
    pivot = entry['logical_pivot'] if corrected else [entry['source_pivot_uv'][0]*sw, entry['source_pivot_uv'][1]*sh]
    pieces += [f'<path d="M {pivot[0]-thickness*5} {pivot[1]} H {pivot[0]+thickness*5} M {pivot[0]} {pivot[1]-thickness*5} V {pivot[1]+thickness*5}" fill="none" stroke="#f6f6ff" stroke-width="{thickness*1.5}"/>', '</svg>']
    return '\n'.join(pieces)


def write_review(entries):
    review = OUT / 'Review'
    review.mkdir(parents=True, exist_ok=True)
    sections = []
    for entry in entries:
        family = entry['family']
        for corrected, label in [(False, 'Source'), (True, 'Calibrated')]:
            (review / f'{family}-{label}-Traces.svg').write_text(svg_review(entry, corrected), encoding='utf-8')
        rows = []
        for index, t in enumerate(entry['trace_measurements'], 1):
            rows.append(f'<tr><td>{index}. {html.escape(t["feature"])}</td><td>{"Fit" if t["fit"] else "Independent review"}</td>'
                        f'<td>{t["angle_before_degrees"]:.3f}° → {t["angle_after_degrees"]:.3f}°</td>'
                        f'<td>{t["endpoint_deviation_after_logical_pixels"]:.3f}</td>'
                        f'<td>±{t["endpoint_uncertainty_upper_bound_logical_pixels"]:.3f}</td></tr>')
        sections.append(f'<section><h2>{family}</h2><p>Source {entry["source_canvas"]}; logical canvas {entry["logical_canvas"]}; pivot {entry["pivot_uv"]}. '
                        f'{html.escape(entry["pivot_measurement_note"])}</p><div class="pair">'
                        f'<figure><object type="image/svg+xml" data="{family}-Source-Traces.svg"></object><figcaption>Untouched source with fresh selected edges</figcaption></figure>'
                        f'<figure><object type="image/svg+xml" data="{family}-Calibrated-Traces.svg"></object><figcaption>Affine geometry preview; engine pixel sampling must be reviewed separately</figcaption></figure></div>'
                        f'<table><tr><th>Trace</th><th>Role</th><th>Angle</th><th>Residual, logical px</th><th>Endpoint uncertainty bound</th></tr>{"".join(rows)}</table>'
                        f'<p class="hash">Source SHA-256: {entry["source_sha256"]}</p></section>')
    document = '<!doctype html><meta charset="utf-8"><title>Original style: measured sprite perspective</title><style>body{background:#10161e;color:#eee;font:16px system-ui;margin:28px}h1,h2{color:#ffd16a}.pair{display:flex;gap:20px}.pair figure{margin:0;width:50%}object{width:100%;height:540px}table{border-collapse:collapse;width:100%}th,td{padding:8px;border-bottom:1px solid #46515b;text-align:left}.hash{font:12px monospace}section{padding:25px 0;border-top:1px solid #46515b}figcaption{padding:8px}</style>'
    document += '<h1>Original-style sprite perspective review</h1><p>Target ground axes ±37.45372°, verticals 90°. Gold traces establish the two-edge fit; teal independent traces have a residual within one logical pixel, red traces do not. The white cross marks the authored service ground anchor reviewed against the new source. Neither a fit edge nor this SVG preview certifies the whole asset. Organic forms are excluded. Endpoint uncertainty is reported separately and does not enlarge the one-pixel criterion.</p>'
    (review / 'Perspective-Review.html').write_text(document + ''.join(sections), encoding='utf-8')


def write_header(entries):
    by_family = {e['family']: e for e in entries}
    assert set(by_family) == set(EXPECTED), 'All seven freshly reviewed families are required before replacing runtime metadata.'
    lines = ['// Generated by Scripts/build_original_style_sprite_calibration.py. Do not hand edit.',
             '// Fresh OriginalStyle-20261010 raster measurements; square output pixels, unchanged source bytes.',
             '#pragma once', '', '#include "CoreMinimal.h"', '#include "Containers/ArrayView.h"', '',
             'namespace RogueArcadeLobbyArt', '{', 'struct FVisual', '{',
             '    const TCHAR* Family;', '    int32 Station;', '    FVector2D Canvas;', '    FVector2D Pivot;',
             '    FIntPoint ImportedCanvas;', '    FVector ProjectionUV;', '};', '',
             'inline TConstArrayView<FVisual> Visuals()', '{', '    static const FVisual Data[] =', '    {']
    for family in EXPECTED:
        e = by_family[family]
        w, h = e['logical_canvas']; px, py = e['pivot_uv']; sw, sh = e['source_canvas']; a, b, c = e['inverse_uv']
        lines.append(f'        {{ TEXT("{family}"), {e["station"]}, FVector2D({w}.0, {h}.0), FVector2D({px:.12f}, {py:.12f}), FIntPoint({sw}, {sh}), FVector({a:.12f}, {b:.12f}, {c:.12f}) }},')
    lines += ['    };', '    return MakeArrayView(Data);', '}', '}', '']
    (ROOT / 'Source/ProjectRogue/RogueArcadeLobbyArt.h').write_text('\n'.join(lines), encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write-header', action='store_true', help='Publish all seven reviewed measurements to runtime metadata.')
    args = parser.parse_args()
    measurements = json.loads(MEASUREMENTS.read_text(encoding='utf-8'))
    assert measurements['revision'] == 'OriginalStyle-20261010'
    specs = measurements['assets']
    assert len({s['family'] for s in specs}) == len(specs)
    if args.write_header:
        assert {s['family'] for s in specs} == set(EXPECTED), 'All seven new sources are required to publish runtime metadata.'
    arithmetic.OUT = OUT  # Arithmetic only; historical SPECS and main() are never invoked.
    entries = []
    for spec in specs:
        assert spec['reviewed_actual_new_source'] is True
        assert (spec['station'], spec['logical_width']) == EXPECTED[spec['family']]
        source = (OUT / spec['source']).resolve()
        assert source.is_relative_to(OUT) and sha(source) == spec['expected_sha256']
        assert spec['pivot_measurement_note'] and spec['endpoint_uncertainty_px'] > 0
        assert all(e.get('measurement_note') for e in spec['edges'])
        assert {e['family'] for e in spec['edges'] if e['fit']} == {'up', 'down'}
        assert sum(bool(e['fit']) for e in spec['edges']) == 2
        assert {'up', 'down', 'vertical'} <= {e['family'] for e in spec['edges'] if not e['fit']}
        entry = arithmetic.calibrate(spec)
        entry['pivot_measurement_note'] = spec['pivot_measurement_note']
        entry['source_endpoint_uncertainty_pixels'] = spec['endpoint_uncertainty_px']
        if 'ground_landmarks' in spec:
            entry['ground_landmark_source_uncertainty_pixels'] = measurements['ground_landmark_uncertainty_source_pixels']
            entry['ground_landmark_measurement_note'] = 'Approximate visible stone-plinth and table-foot ground centers, freshly reviewed on the new source. These are placement guides, not certified collision boundaries.'
        for trace in entry['trace_measurements']:
            if trace['family'] == 'vertical':
                trace['endpoint_uncertainty_upper_bound_logical_pixels'] = 2 * spec['endpoint_uncertainty_px'] * spec['logical_width'] / entry['source_canvas'][0]
        entry['all_independent_traces_within_one_logical_pixel'] = all(t['after_within_one_logical_pixel'] for t in entry['trace_measurements'] if not t['fit'])
        assert sha(source) == spec['expected_sha256'], 'Source changed during measurement.'
        entries.append(entry)
    if args.write_header:
        write_header(entries)
    result = dict(schema='original-style-renderer-affine-v1', revision='OriginalStyle-20261010',
                  source_rasters_unchanged=True, measurements_sha256=sha(MEASUREMENTS),
                  camera=dict(pitch=-50, yaw=-45, roll=0, ground_slope=TARGET, ground_angle_degrees=math.degrees(math.atan(TARGET))),
                  world_units_per_logical_pixel=3,
                  renderer_contract='Quantize output UV on the declared logical canvas before inverse affine UV. Reject out-of-source UV. Nearest, no mips. Calibrated SVG is a continuous affine diagnostic, not GPU pixel proof.',
                  interpretation='New manually selected source edges; two establish each affine fit. Independent edges and stated endpoint uncertainty expose local drawing disagreement. Whole-asset certification remains false. Ground pivots require final engine contact review.',
                  header_updated=args.write_header, assets=entries, entries=entries)
    (OUT / 'Sprite-Calibration.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    write_review(entries)
    print(json.dumps([dict(family=e['family'], canvas=e['logical_canvas'], pivot=e['pivot_uv'],
                           independent_max_residual=e['maximum_review_endpoint_deviation_logical_pixels'],
                           all_independent_within_one_pixel=e['all_independent_traces_within_one_logical_pixel']) for e in entries], indent=2))


if __name__ == '__main__':
    main()
