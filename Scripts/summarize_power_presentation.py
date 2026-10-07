"""Build an honest gallery of completed compact Power presentation captures.

Normal/invested reports are supplied explicitly. A missing or failed capture is
retained as a limitation, rather than borrowing an older screenshot. This is a
review contact sheet, not replacement game art.
"""
import argparse
import html
import json
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser()
parser.add_argument('--report', type=Path, action='append', required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
font = ImageFont.load_default(size=14)
cards = []
coverage = []
selected = {}
report_records = []
for report_path in args.report:
    report = json.loads(report_path.read_text(encoding='utf-8-sig'))
    folder = report_path.parent
    arm = 'Invested' if report.get('invested_scene') else 'Normal'
    if report.get('reduced_effects'):
        arm += '-Reduced'
    if report.get('road_overlap_stress'):
        arm += '-RoadStress'
    report_records.append(dict(report=str(report_path.resolve()), failures=report.get('failures'), fixture=report.get('fixture')))
    for clip in report.get('clips', []):
        # Explicit argument order is authoritative. A later scoped correction
        # supersedes only its matching item, while earlier report failures stay
        # visible below. Never mix an old frame link with a new preview image.
        selected[(arm, clip['id'])] = (report_path, folder, clip)
for (arm, identifier), (report_path, folder, clip) in selected.items():
    files = sorted(folder.glob(identifier.removeprefix('PowerAscension.') + '-[0-9][0-9][0-9][0-9].png'))
    record = dict(id=identifier, parent=clip['parent'], branch=clip['branch'], arm=arm,
                  report=str(report_path.resolve()), frames=len(files), actual_damage=clip['actual_damage'])
    coverage.append(record)
    if not files:
        cards.append('<p>Missing captures: ' + html.escape(identifier) + '</p>')
        continue
    observations = clip.get('frame_observations', [])
    chosen = max(range(len(files)), key=lambda i: observations[i].get('active_vfx', 0) if i < len(observations) else 0)
    image = Image.open(files[chosen]).convert('RGB')
    image.thumbnail((480, 270), Image.Resampling.NEAREST)
    sheet = Image.new('RGB', (480, 300), (15, 22, 24))
    sheet.paste(image, ((480-image.width)//2, 0))
    title = identifier.removeprefix('PowerAscension.') + ' / ' + arm
    ImageDraw.Draw(sheet).text((8, 278), title, font=font, fill=(228, 215, 184))
    filename = arm + '-' + identifier.replace('.', '-') + '.jpg'
    sheet.save(args.output/filename, quality=93)
    links = ' '.join('<a href="' + html.escape(f.resolve().as_uri(), quote=True) + '">Frame ' + str(i) + '</a>' for i, f in enumerate(files))
    cards.append('<article data-parent="' + html.escape(clip['parent']) + '"><h2>' + html.escape(title) + '</h2><img src="' + filename + '"><p>' + links + '</p><p>Measured damage: ' + str(round(clip['actual_damage'])) + '</p></article>')
coverage.extend(report_records)
report_links = ''.join('<li><a href="' + html.escape(Path(r['report']).as_uri(), quote=True) + '">' + html.escape(Path(r['report']).parent.name) + '</a>: ' + str(r['failures']) + ' recorded failures</li>' for r in report_records)
page = '''<!doctype html><html lang="en"><meta charset="utf-8"><title>Power presentation review</title>
<style>body{background:#101719;color:#e4d7b8;font:16px system-ui;margin:24px}h1{font-size:28px}h2{font-size:16px}main{display:grid;grid-template-columns:repeat(auto-fill,minmax(480px,1fr));gap:16px}article{background:#1b272b;padding:12px}img{width:100%;max-width:480px;image-rendering:pixelated}a{color:#aacdcc}input{padding:10px;width:340px}</style>
<h1>Non-summon Power presentation</h1><p>Actual game captures at the ordinary camera. These compact samples establish catalog coverage, not complete motion or GPU acceptance. Original frames and per-run reports remain available. Invested means legal compatible fixture purchases with five ranks for uncapped upgrades. Later explicitly supplied family corrections replace only their matching preview cards; historical report failures remain recorded.</p>
<details><summary>Capture reports, including retained failures</summary><ul>''' + report_links + '''</ul></details><input id="filter" placeholder="Filter by Power"><main>''' + ''.join(cards) + '''</main><script>filter.oninput=()=>document.querySelectorAll('article').forEach(x=>x.hidden=!x.textContent.toLowerCase().includes(filter.value.toLowerCase()))</script></html>'''
(args.output/'Review.html').write_text(page, encoding='utf-8')
(args.output/'Coverage.json').write_text(json.dumps(coverage, indent=2)+'\n', encoding='utf-8')
print(json.dumps(dict(clips=sum('id' in x for x in coverage), output=str(args.output.resolve()))))
