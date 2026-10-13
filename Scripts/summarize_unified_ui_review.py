"""Link original production screenshots and their bounded validation report."""
import argparse
import html
import json
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('--report', type=Path, required=True)
args = p.parse_args()
report = json.loads(args.report.read_text(encoding='utf-8-sig'))
folder = args.report.parent
cards = []
for name in report['screenshots']:
    if not (folder/name).is_file():
        raise FileNotFoundError(name)
    safe = html.escape(name, quote=True)
    cards.append(f'<article><h2>{safe}</h2><a href="{safe}"><img src="{safe}" alt="{safe}"></a></article>')
page = '''<!doctype html><html lang="en"><meta charset="utf-8"><title>Chronicles of Styx — UI polish</title>
<style>body{background:#000;color:#e4d7b8;font:16px system-ui;margin:24px}h1{font-size:28px}h2{font-size:16px}main{display:grid;grid-template-columns:repeat(auto-fit,minmax(520px,1fr));gap:20px}article{background:#000;border:1px solid #594326;padding:12px}img{width:100%;image-rendering:pixelated}a{color:#aacdcc}</style>
<h1>Chronicles of Styx — UI polish</h1><p>Original screenshots from the production renderer. Click an image to inspect it at full size.</p>'''
page += f'<p>{report["passed"]} checks passed; {report["failures"]} failures. <a href="Report.json">Validation report</a></p>'
page += '<p>'+html.escape(report['limits'])+'</p><main>'+''.join(cards)+'</main></html>'
(folder/'Review.html').write_text(page, encoding='utf-8')
print(json.dumps({'screenshots':len(cards),'failures':report['failures'],'review':str((folder/'Review.html').resolve())}))
