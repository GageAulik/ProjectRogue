"""Assemble native evidence and untouched game screenshots into a local review."""
import argparse
import hashlib
import html
import json
import os
from pathlib import Path
from urllib.parse import quote

parser = argparse.ArgumentParser()
parser.add_argument('--native', action='append', required=True)
parser.add_argument('--visual', action='append', required=True)
parser.add_argument('--output', default='Final', help='Review folder beneath Saved/Validation/MourningCauseway')
args = parser.parse_args()
project = Path(__file__).resolve().parents[1]
base = project / 'Saved/Validation/MourningCauseway'
out = (base / args.output).resolve()
if not out.is_relative_to(base.resolve()):
    raise SystemExit('Review output must remain beneath the Causeway validation folder')
out.mkdir(parents=True, exist_ok=True)

def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))

def link(path):
    return quote(os.path.relpath(path, out).replace('\\', '/'), safe='/.-')

native = []
latest_tests = {}
initial_failures = set()
for label in args.native:
    p = base / 'Runs' / label / 'Report/index.json'
    data = read(p)
    if data['notRun'] or data['inProcess']:
        raise SystemExit(f'Incomplete native evidence: {label}')
    for test in data['tests']:
        key = test['fullTestPath']
        if test['state'] != 'Success':
            initial_failures.add(key)
        latest_tests[key] = test
    native.append((label, p, data))
unresolved = [k for k, t in latest_tests.items() if t['state'] != 'Success']
if unresolved:
    raise SystemExit('Unresolved native failures: ' + ', '.join(unresolved))

groups = ['Hoplite · Arbalist · Keres', 'Idol · Chain Bearer · Colossus',
          'Seer · Marshal · Cantor', 'Executioner · Titan · Hierophant',
          'Four Scroll champions', 'Aeacus']
scenes = [f'{g} — {pose}' for g in groups for pose in ['idle', 'warning', 'release']]
scenes += ['Western chalice', 'Eastern chalice', 'Funeral Procession',
           'Consolidated XP field', 'Lit memorial brazier', 'Bridge end', 'Last Passage roster']
visual = []
for label in args.visual:
    folder = base / 'Runs' / label / 'User/Saved/Validation/MourningCauseway/Visual' / label
    data = read(folder / 'Report.json')
    if data['failures'] or len(data['screenshots']) < len(scenes):
        raise SystemExit(f'Incomplete or failed visual fixture: {label}')
    if len(data['screenshots']) > len(scenes) and len(data.get('scenes', [])) != len(data['screenshots']):
        raise SystemExit(f'Missing extended scene metadata: {label}')
    for shot in data['screenshots']:
        if not (folder / shot).is_file():
            raise SystemExit(f'Missing screenshot: {shot}')
    visual.append((label, folder, data))

xp_path = base / 'Runs' / args.native[0] / 'User/Saved/Validation/MourningCauseway/XPComparison.json'
xp = read(xp_path)
if not xp['passed']:
    raise SystemExit('Failed experience workload comparison')

parts = ['''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mourning Causeway — validation review</title><style>
body{background:#10181c;color:#e5e9e5;font:16px/1.6 system-ui;margin:0;padding:36px;max-width:1550px;margin:auto}
h1,h2{color:#dec184;font-family:Georgia,serif}h1{font-size:42px;margin-bottom:4px}a{color:#a6d4e0}
.meta{color:#a6b9bd}.cards,.gallery{display:grid;grid-template-columns:repeat(auto-fit,minmax(340px,1fr));gap:20px}
figure,.card{margin:0;background:#19262b;padding:16px;border:1px solid #40525a;border-radius:8px}
figure img{display:block;width:100%;image-rendering:pixelated}figcaption{margin-top:8px}
table{border-collapse:collapse;width:100%}td,th{text-align:left;padding:9px;border-bottom:1px solid #40525a}
details{margin:24px 0}summary{cursor:pointer;font-size:23px;color:#dec184}.ok{color:#a7d3a6}
</style><h1>The Mourning Causeway</h1><p class="meta">Chapter III · 25-minute crossing + 5-minute Last Passage · Aeacus at 30:00</p>
<p>New bridge world, seventeen enemy and boss archetypes, two collectible evolution chalices, sixteen achievements, and exact-value XP consolidation.</p>
<p>These are captures from production actors in an isolated editor fixture at the unchanged gameplay camera. Poses are frozen for inspection. They are not a full-run balance or frame-rate simulation.</p><div class="cards">''']
for label, path, data in native:
    count = data['succeeded'] + data.get('succeededWithWarnings', 0)
    history = f'<br>{data["failed"]} initial failures, resolved in the focused rerun below.' if data['failed'] else ''
    parts.append(f'<div class="card"><strong class="ok">{count} native tests passed</strong><br>{html.escape(label)} · {data["totalDuration"]:.2f}s test execution{history}<br><a href="{link(path)}">Detailed results</a></div>')
parts.append(f'<div class="card"><strong>{sum(len(d["screenshots"]) for _, _, d in visual)} game-rendered captures</strong><br>1600 × 900 and 1920 × 1080<br><a href="{link(project / "Docs/PatchNotes-MourningCauseway.md")}">Patch notes</a> · <a href="{link(project / "Docs/MourningCauseway.md")}">Gameplay rules</a></div></div>')
parts.append(f'<p class="ok">{len(latest_tests)} distinct native tests have passing final results. Initial failed reports remain linked above; focused reruns resolve their exact test identities.</p>')
parts.append('<h2>XP workload comparison</h2><p>Same seeded drops and current ledger, with consolidation enabled or disabled. All cases preserve the exact raw XP and the 256-actor cap. Creation work and repeated refresh cost are separate.</p><table><tr><th>Drops</th><th>Consolidation</th><th>Records</th><th>Raw XP</th><th>Total insertion</th><th>Refresh median / p95</th></tr>')
for c in xp['cases']:
    parts.append(f'<tr><td>{c["drops"]:,}</td><td>{"On" if c["consolidationEnabled"] else "Off"}</td><td>{c["recordsAfterRefresh"]:,}</td><td>{c["remainingRawXP"]:,}</td><td>{c["spawnMilliseconds"]:.2f} ms</td><td>{c["refreshMedianMilliseconds"]:.3f} / {c["refreshP95Milliseconds"]:.3f} ms</td></tr>')
parts.append(f'</table><p class="meta">{html.escape(xp["limitations"])} <a href="{link(xp_path)}">Raw comparison data</a></p>')
for index, (label, folder, data) in enumerate(visual):
    parts.append(f'<details {"open" if not index else ""}><summary>{data["width"]} × {data["height"]} — {data["checks"]} fixture checks passed</summary><p><a href="{link(folder / "Report.json")}">Capture checks</a></p><div class="gallery">')
    titles = scenes + [entry['name'].replace('-', ' ') for entry in data.get('scenes', [])[len(scenes):]]
    for title, shot in zip(titles, data['screenshots']):
        src = link(folder / shot)
        parts.append(f'<figure><a href="{src}"><img loading="lazy" src="{src}" alt="{html.escape(title)}"></a><figcaption>{html.escape(title)}</figcaption></figure>')
    parts.append('</div></details>')
parts.append('<h2>Practical limits</h2><p>No playable ZIP was packaged or launched. The thirty-minute difficulty curve and continuous moving-crowd readability still need a human playtest. Roster captures show idle, first-attack warning and release; Aeacus warning and release use phase three. They do not show every pattern or prove full animation continuity.</p><p>Native timing measures CPU pickup work; it makes no GPU or overall FPS claim. Existing Evolution balance work remains in the shared checkout.</p></html>')
(out / 'Review.html').write_text('\n'.join(parts), encoding='utf-8')
summary = {'native': [{'label': n, 'passed': d['succeeded'] + d.get('succeededWithWarnings', 0), 'failed': d['failed']} for n, _, d in native],
           'visual': [{'label': n, 'width': d['width'], 'height': d['height'], 'captures': len(d['screenshots']), 'failures': d['failures']} for n, _, d in visual],
           'effectivePassed': len(latest_tests), 'resolvedFailures': sorted(initial_failures),
           'xpConserved': xp['passed'], 'packaged': False}
(out / 'Summary.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
paths = sorted(p for p in (project / 'Source/ProjectRogue').iterdir() if p.suffix in {'.h', '.cpp', '.inl'})
(out / 'SourceManifest.sha256').write_text('\n'.join(hashlib.sha256(p.read_bytes()).hexdigest() + '  ' + p.relative_to(project).as_posix() for p in paths) + '\n', encoding='utf-8')
print(json.dumps({'review': str(out / 'Review.html'), **summary}, indent=2))
