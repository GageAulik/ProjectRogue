"""Consolidate completed UI-overhaul evidence; never treat launch as success."""
from pathlib import Path
import hashlib
import json

project = Path(__file__).resolve().parents[1]
root = project / 'Saved/Validation/UIOverhaul-20261013'

def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))

def record(path, kind):
    report = read(path)
    assert report['failures'] == 0, path
    images = list(path.parent.glob('*.png'))
    for name in report.get('screenshots', []):
        assert (path.parent / name).is_file(), (path, name)
    return {'kind': kind, 'report': str(path.relative_to(project)),
            'passed': report['passed'], 'failures': report['failures'],
            'screenshots': len(images), 'limits': report.get('limits', '')}

captures = []
for label in ['UIOverhaul13Baseline01', 'UIOverhaul13Menus02',
              'UIOverhaul13Rework01', 'UIOverhaul13Cleanup01', 'UIOverhaul13Polish02']:
    captures.append(record(project / 'Saved/Validation/UnifiedUI' / label / 'Report.json', label))
for label in ['Standard', 'Small', 'Wide']:
    summary = read(root / 'Settings02' / label / 'Summary.json')
    assert summary['running'] is False and summary['protected_player_files_unchanged']
    captures.append(record(Path(summary['report']), 'Settings-' + label))
launch = read(root / 'Launch02/Fresh/Summary.json')
assert launch['running'] is False and launch['protected_player_files_unchanged']
captures.append(record(Path(launch['report']), 'Fresh-launch'))

native = read(root / 'Native02/Report/index.json')
assert native['failed'] == native['notRun'] == native['inProcess'] == 0
assert all(t['state'] == 'Success' for t in native['tests'])
native_tests = len(native['tests'])
guards = [read(root / name) for name in ['ProtectedStateAfter.json', 'ProtectedStateSupplementAfter.json']]
assert all(not g['differences'] for g in guards)
assert 'Result: Succeeded' in (root / 'Build-Final-Succeeded.log').read_text(encoding='utf-8-sig')
manifest = read(project / 'ArtSource/UIOverhaul-20261013/Implementation/Asset-Manifest.json')
for asset in manifest['assets']:
    source = project / 'ArtSource/UIOverhaul-20261013/Implementation' / asset['file']
    assert hashlib.sha256(source.read_bytes()).hexdigest() == asset['sha256'], source

result = {
    'status': 'build_and_bounded_validation_passed',
    'build_log': 'Saved/Validation/UIOverhaul-20261013/Build-Final-Succeeded.log',
    'native_report': 'Saved/Validation/UIOverhaul-20261013/Native02/Report/index.json',
    'native_tests': native_tests,
    'native_tests_with_warnings': native['succeededWithWarnings'],
    'native_failures': native['failed'],
    'capture_runs': captures,
    'render_checks_passed': sum(r['passed'] for r in captures),
    'render_failures': sum(r['failures'] for r in captures),
    'production_screenshots': sum(r['screenshots'] for r in captures),
    'protected_files_unchanged': sum(g['protected_files_now'] for g in guards),
    'frozen_sources_unchanged': len(manifest['assets']),
    'visual_review_documents': ['VisualReview-Initial.md', 'VisualReview-Final.md', 'Settings-VisualReview.md'],
    'limits': 'Bounded rendered/automated evidence plus the exact visual-review scope in the linked documents; not exhaustive viewport coverage, a human-device session, balance certification, or a rebuilt packaged release. Initial Polish01/Menus01 captures predate spacing repairs. Settings01/Standard was cancelled before captures. The 34-file supplemental guard begins before native/render tests, after initial import.'
}
(root / 'Summary.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({key: result[key] for key in ['status', 'native_tests', 'native_failures', 'render_checks_passed', 'render_failures', 'production_screenshots', 'protected_files_unchanged', 'frozen_sources_unchanged']}))
