"""Import a reviewed seven-family MirroredRed native capture in Unreal.

External inspection: --manifest <path> --validate-only. Unreal commandlet:
-MirroredRedNativeManifest=<path> -MirroredRedImportLabel=<fresh-label>.
Selection and imports preserve the earlier Canopy pipeline and its source art.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import importlib.util
import json
from pathlib import Path
import re
import shutil
import sys

PROJECT = Path(__file__).resolve().parents[1]
ART = PROJECT / 'ArtSource/LobbyRestart/MirroredRed-20261009/NativeRendered'
EVIDENCE = PROJECT / 'Saved/Validation/MirroredRed-20261009'
GUIDES = PROJECT / 'ArtSource/LobbyRestart/MirroredRed-20261009/Guides'
DEST = '/Game/Art/LobbyRestart/DimensionalPass'
SCHEMA = 'mirrored-red-seven-native-v1'
spec = importlib.util.spec_from_file_location('_mirrored_native_checks', PROJECT / 'Scripts/import_native_dimensional_bakes.py')
checks = importlib.util.module_from_spec(spec)
spec.loader.exec_module(checks)
CANVASES = dict(Monument=(256, 312), Library=(200, 224), Equipment=(224, 200),
                Merchant=(296, 272), Chest=(160, 128), Portal=(160, 264), Canopy=(336, 384))
require, hashed, read = checks.require, checks.hashed, checks.json_read
pair_equal = checks.pair_equal
STAT_FIELDS = ('transparent_pixels', 'opaque_pixels', 'partial_alpha_pixels', 'transparent_rgb_max',
               'four_corners_transparent', 'alpha_bounds_exclusive', 'transparent_margins_left_top_right_bottom')


def write(path, value):
    path.write_text(json.dumps(value, indent=2, allow_nan=False) + '\n', encoding='utf-8')


def below(value, root, label):
    path = Path(value).resolve()
    require(path.is_relative_to(root.resolve()), label + ' must remain below ' + str(root))
    return path


def validate_capture(directory):
    """Verify the complete actual capture before any source selection/import."""
    directory = below(directory, EVIDENCE, 'New native capture')
    capture_path = directory / 'Report.json'
    capture = read(capture_path)
    require(capture.get('passed') is True and capture.get('render_resources_ready') is True,
            'Actual whole-family render did not pass or render resources were not ready')
    require(capture.get('native_render_no_downsampling') is True and
            capture.get('antialiasing_motionblur_bloom_disabled') is True,
            'Actual capture does not establish direct native raster settings')
    families = capture.get('families', [])
    require(len(families) == len(CANVASES) and {f.get('family') for f in families} == set(CANVASES),
            'A single capture must contain exactly the seven distinct native families')
    require(capture.get('selected_family_count') == len(CANVASES) and
            capture.get('captured_family_count') == len(CANVASES) and
            len(capture.get('selected_family_names', [])) == len(CANVASES) and
            set(capture['selected_family_names']) == set(CANVASES), 'Capture family scope is incomplete')
    inputs = {'capture_report': hashed(capture_path)}
    prepared = []
    for name, canvas in CANVASES.items():
        record = next(f for f in families if f['family'] == name)
        metadata_path = directory / (name + '-Metadata.json')
        metadata = read(metadata_path)
        require(metadata == record, name + ': per-family metadata differs from aggregate report')
        require(all(metadata.get(k) is True for k in ('passed', 'readback_succeeded', 'png_saved',
                'capture_frame_contains_all_mesh_vertices')), name + ': incomplete or failed geometry capture')
        require(pair_equal(metadata.get('native_dimensions'), canvas, 0), name + ': native canvas differs')
        require(metadata.get('capture_camera_pitch_yaw_roll') == [-50, -45, 0] and
                abs(metadata.get('world_units_per_native_pixel', 0) - 2.34375) <= 1e-8 and
                abs(metadata.get('orthographic_width', 0) - canvas[0] * 2.34375) <= 1e-6,
                name + ': capture camera or pixel density differs')
        guide_path = GUIDES / f'{name}-Projection{canvas[0]}x{canvas[1]}.json'
        require(Path(metadata['guide_json']).resolve() == guide_path.resolve(), name + ': unexpected guide path')
        guide = read(guide_path)
        require(guide.get('camera_pitch') == -50 and guide.get('camera_yaw') == -45 and
                pair_equal(guide.get('native_canvas'), canvas, 0) and
                abs(guide.get('shared_world_units_per_native_pixel', 0) - 2.34375) <= 1e-8,
                name + ': actual guide projection differs')
        pivot, uv = guide['ground_center_native'], guide['ground_center_uv']
        require(pair_equal(metadata.get('ground_center_native'), pivot) and
                pair_equal(metadata.get('ground_center_uv'), uv) and
                pair_equal(uv, [pivot[0] / canvas[0], pivot[1] / canvas[1]]) and
                0 < pivot[0] < canvas[0] and 0 < pivot[1] < canvas[1], name + ': guide/capture pivot differs')
        png = directory / (name + '-Native.png')
        require(Path(metadata['png']).resolve() == png.resolve(), name + ': PNG not from this actual capture')
        stats = checks.inspect_rgba_png(png, canvas)
        require(all(stats[k] == metadata.get(k) for k in STAT_FIELDS), name + ': decoded PNG and capture statistics differ')
        inputs[name + '_capture_metadata'] = hashed(metadata_path)
        inputs[name + '_capture_png'] = hashed(png)
        inputs[name + '_guide'] = hashed(guide_path)
        prepared.append(dict(name=name, png=str(png.resolve()), asset=DEST + '/T_DimensionalNative' + name,
                             sha256=hashed(png)['sha256'], native_dimensions=list(canvas),
                             ground_pivot_native=pivot, ground_pivot_uv=uv, png_inspection=stats,
                             capture_metadata=str(metadata_path.resolve()),
                             capture_metadata_sha256=hashed(metadata_path)['sha256'],
                             guide_sha256=hashed(guide_path)['sha256']))
    return prepared, inputs


def validate_manifest(manifest_path):
    manifest_path = below(manifest_path, ART, 'MirroredRed manifest')
    require(manifest_path.name == 'Native-Render-Manifest.json', 'Unexpected manifest filename')
    data = read(manifest_path)
    require(data.get('schema') == SCHEMA and data.get('reviewed_for_import') is True,
            'Missing reviewed MirroredRed whole-family manifest')
    require(isinstance(data.get('review_note'), str) and data['review_note'].strip(), 'Missing actual image review note')
    entries = data.get('textures', [])
    require(len(entries) == len(CANVASES) and {e.get('name') for e in entries} == set(CANVASES),
            'Manifest must select all seven distinct families')
    prepared, inputs = validate_capture(data['capture_directory'])
    checks.check_hash(Path(data['capture_directory']) / 'Report.json', data['capture_report_sha256'], 'Capture report')
    inputs['manifest'] = hashed(manifest_path)
    for actual in prepared:
        name = actual['name']
        entry = next(e for e in entries if e['name'] == name)
        require(entry.get('reviewed') is True, name + ': not marked visually inspected')
        for key in ('sha256', 'native_dimensions', 'ground_pivot_native', 'ground_pivot_uv',
                    'capture_metadata', 'capture_metadata_sha256', 'guide_sha256', 'asset'):
            require(entry.get(key) == actual[key], name + ': selected ' + key + ' differs from actual capture')
        require(entry.get('file') == name + '-Native.png', name + ': source filename override refused')
        png = below(manifest_path.parent / entry['file'], manifest_path.parent, name + ' source')
        inputs[name + '_selected_png'] = checks.check_hash(png, actual['sha256'], name + ' unchanged source copy')
        actual['png'] = str(png)
    return prepared, inputs, data['review_note']


def command_value(command, name):
    match = re.search(r'(?:^|\s)-' + re.escape(name) + r'=(?:"([^"]+)"|(\S+))', command)
    return next((v for v in match.groups() if v is not None), None) if match else None


def main():
    try:
        import unreal
    except ImportError:
        unreal = None
    if unreal is None:
        parser = argparse.ArgumentParser(description=__doc__)
        parser.add_argument('--manifest', required=True, type=Path)
        parser.add_argument('--validate-only', action='store_true', required=True)
        args = parser.parse_args()
        entries, inputs, note = validate_manifest(args.manifest)
        print(json.dumps(dict(validation_only=True, family_count=len(entries), input_hashes=inputs,
                              review_note=note, source_pixels_modified=False), indent=2))
        return
    command = unreal.SystemLibrary.get_command_line()
    manifest_arg = command_value(command, 'MirroredRedNativeManifest')
    label = command_value(command, 'MirroredRedImportLabel')
    require(manifest_arg is not None and label is not None and re.fullmatch(r'[A-Za-z0-9_-]+', label),
            'Supply -MirroredRedNativeManifest=<path> and a fresh -MirroredRedImportLabel=<label>')
    run = EVIDENCE / 'NativeImport' / label
    require(not run.exists(), 'Import evidence already exists; choose a fresh import label')
    run.mkdir(parents=True)
    report = dict(schema=SCHEMA, utc=datetime.now(timezone.utc).isoformat(),
                  manifest=str(Path(manifest_arg).resolve()), native_png_validation_passed=False,
                  import_executed=False, import_scope_passed=False, failures=[],
                  scope='Whole reviewed mirrored-red native family import; actual runtime placement, traversal and visual review remain separate.')
    try:
        entries, inputs, note = validate_manifest(manifest_arg)
        report.update(native_png_validation_passed=True, input_hashes=inputs, review_note=note, textures=entries)
        historical = PROJECT / 'ArtSource/LobbyRestart/DimensionalPass/NativeRendered'
        preserved = {str(p): hashed(p)['sha256'] for p in historical.rglob('*') if p.is_file()}
        originals = run / 'PreviousNativeAssets'
        originals.mkdir()
        backups = []
        for name in CANVASES:
            old = PROJECT / 'Content/Art/LobbyRestart/DimensionalPass' / ('T_DimensionalNative' + name + '.uasset')
            require(old.is_file(), 'Expected existing runtime native texture is missing: ' + name)
            copy = originals / old.name
            shutil.copy2(old, copy)
            require(hashed(copy)['sha256'] == hashed(old)['sha256'], 'Previous texture backup differs: ' + name)
            backups.append(dict(original=hashed(old), backup=hashed(copy)))
        report['previous_native_asset_backups'] = backups
        # Reuse the established strict texture settings/output whitelist and
        # protected-material/map check without invoking its canopy-only main.
        checks.ART = Path(manifest_arg).resolve().parent
        checks.MANIFEST = Path(manifest_arg).resolve()
        checks.DEST = DEST
        checks.import_prepared(unreal, entries, report)
        require(preserved == {str(p): hashed(p)['sha256'] for p in historical.rglob('*') if p.is_file()},
                'Earlier native source artwork or historical manifest changed during import')
        report['historical_native_sources_unchanged'] = True
        report['runtime_texture_assets'] = [hashed(PROJECT / 'Content/Art/LobbyRestart/DimensionalPass' /
                                                  ('T_DimensionalNative' + name + '.uasset')) for name in CANVASES]
    except Exception as error:
        report['failures'].append(type(error).__name__ + ': ' + str(error))
    finally:
        write(run / 'Import-Report.json', report)
    print(json.dumps(dict(native_png_validation_passed=report['native_png_validation_passed'],
                          import_executed=report['import_executed'], import_scope_passed=report['import_scope_passed'],
                          failures=report['failures'], evidence=str(run / 'Import-Report.json')), indent=2))
    if report['failures']:
        raise RuntimeError('MirroredRed native import failed; retain its evidence and previous-asset backups')


if __name__ == '__main__':
    main()
