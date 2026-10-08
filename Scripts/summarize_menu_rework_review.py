"""Build a local, responsive gallery from completed UI capture reports.

Original screenshots and reports are linked in place, never resized or replaced.
Usage:
  python Scripts/summarize_menu_rework_review.py --reports <Report.json> ... \
    --output Saved/Validation/MenuRework-20261007/Review.html \
    --consent <consent Report.json> ...
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
from html import escape
import json
import os
from pathlib import Path
import re
import struct
from urllib.parse import quote


def relative_url(path: Path, output: Path) -> str:
    """Return portable file-relative URLs, including spaces and special names."""
    try:
        relative = Path(os.path.relpath(path.resolve(), output.parent.resolve()))
    except ValueError as error:
        raise ValueError('Keep the gallery and capture files on the same drive.') from error
    return quote(relative.as_posix(), safe='/')


def png_dimensions(path: Path) -> tuple[int, int] | None:
    if not path.is_file():
        return None
    with path.open('rb') as stream:
        header = stream.read(24)
    if len(header) < 24 or header[:8] != b'\x89PNG\r\n\x1a\n':
        return None
    return struct.unpack('>II', header[16:24])


def title_for(filename: str) -> str:
    stem = Path(filename).stem
    stem = re.sub(r'^\d+-', '', stem)
    stem = re.sub(r'^\d+x\d+-Text\d+-', '', stem, flags=re.IGNORECASE)
    return stem.replace('-', ' ').replace('_', ' ')


def category_for(filename: str) -> str:
    name = Path(filename).stem.lower()
    if 'results' in name:
        return 'results'
    if any(word in name for word in ('campfire', 'characters', 'talent')):
        return 'characters'
    return 'other'


def numeric_count(report: dict, field: str) -> str:
    value = report.get(field)
    return str(value) if isinstance(value, int) and not isinstance(value, bool) else 'not recorded'


def load_group(path: Path, output: Path, consent: bool) -> tuple[str, int, int]:
    report = json.loads(path.read_text(encoding='utf-8-sig'))
    if not isinstance(report, dict):
        raise ValueError(f'Report is not a JSON object: {path}')
    shots = report.get('screenshots', [])
    if not isinstance(shots, list) or not all(isinstance(shot, str) for shot in shots):
        raise ValueError(f'Report screenshots must be a list of paths: {path}')
    observations = report.get('observations', [])
    observed = {row['file']: row for row in observations
                if isinstance(row, dict) and isinstance(row.get('file'), str)} if isinstance(observations, list) else {}
    cards, present = [], 0
    categories: set[str] = set()
    for shot in shots:
        image_path = path.parent / shot
        dimensions = png_dimensions(image_path)
        category = category_for(shot)
        categories.add(category)
        title = title_for(shot)
        href = escape(relative_url(image_path, output), quote=True)
        observation = observed.get(shot, {})
        details = []
        if dimensions:
            present += 1
            details.append(f'{dimensions[0]} × {dimensions[1]}')
        reading = observation.get('reading_scale', report.get('reading_scale'))
        if isinstance(reading, (int, float)):
            details.append(f'text {reading * 100:g}%')
        detail_page = observation.get('results_detail_page')
        if category == 'results' and isinstance(detail_page, int):
            details.append(f'detail page {detail_page + 1}')
        if observation.get('last_save_succeeded') is False:
            details.append('save failure fixture')
        if dimensions:
            photo = (f'<a class="photo" href="{href}" target="_blank" rel="noopener" aria-label="Open full-size {escape(title, quote=True)}">'
                     f'<img src="{href}" alt="{escape(title, quote=True)}" loading="lazy" decoding="async" '
                     f'width="{dimensions[0]}" height="{dimensions[1]}"></a>')
        else:
            photo = f'<div class="missing">Screenshot missing or not a valid PNG.<br><a href="{href}">Recorded path</a></div>'
        cards.append(f'<figure class="card" data-category="{category}">{photo}<figcaption>'
                     f'<strong>{escape(title)}</strong><span>{escape(" · ".join(details))}</span>'
                     f'<small>{escape(Path(shot).name)}</small></figcaption></figure>')
    heading = ('Startup consent · ' if consent else '') + path.parent.name
    mode = report.get('mode', 'startup consent capture' if consent else 'mode not recorded')
    failures = report.get('failures')
    status_class = 'fail' if isinstance(failures, int) and failures > 0 else 'quiet'
    facts = (f'{len(shots)} recorded screenshots · {present} available PNGs · '
             f'Passed assertions: {numeric_count(report, "passed")} · Failed assertions: {numeric_count(report, "failures")}')
    description = []
    for key, label in (('coverage', 'Coverage'), ('limits', 'Limits')):
        value = report.get(key)
        if isinstance(value, str) and value:
            description.append(f'<p><strong>{label}.</strong> {escape(value)}</p>')
    if consent and not report.get('limits'):
        description.append('<p><strong>Limits.</strong> This report records startup-consent captures and assertions. '
                           'Its counts do not establish live report delivery or gameplay balance.</p>')
    checks = report.get('checks', [])
    failed_checks = [check for check in checks if isinstance(check, str) and check.startswith('FAIL')]
    if failed_checks:
        description.append('<div class="failure-list"><strong>Recorded failures</strong><ul>' +
                           ''.join(f'<li>{escape(check)}</li>' for check in failed_checks) + '</ul></div>')
    run_meta = []
    if report.get('created_utc'):
        run_meta.append(escape(str(report['created_utc'])))
    run_meta.append(f'<a href="{escape(relative_url(path, output), quote=True)}" target="_blank" rel="noopener">Open original report</a>')
    html = (f'<section class="run" data-categories="{escape(" ".join(sorted(categories)))}">'
            f'<header class="run-header"><h2>{escape(heading)}</h2><p class="mode">{escape(str(mode))}</p>'
            f'<p class="{status_class}">{escape(facts)}</p><p class="meta">{" · ".join(run_meta)}</p></header>'
            f'<details class="evidence"><summary>Coverage and review limits</summary>{"".join(description) or "<p>No coverage or limits were recorded in this report.</p>"}</details>'
            f'<div class="gallery">{"".join(cards)}</div></section>')
    return html, len(shots), present


CSS = """
:root{color-scheme:dark;font-family:Georgia,'Times New Roman',serif;background:#000;color:#eee5cf}
*{box-sizing:border-box}body{margin:0}main{max-width:1800px;margin:auto;padding:32px clamp(14px,3vw,48px) 64px}
h1{font-size:clamp(28px,4vw,46px);font-weight:normal;margin:0 0 14px}h2{font-size:clamp(22px,2.5vw,30px);font-weight:normal;margin:0 0 8px;overflow-wrap:anywhere}
p{line-height:1.55}.intro{max-width:1020px;color:#cec5b3}.notice{color:#bcb39f;font-size:14px}.toolbar{position:sticky;top:0;z-index:5;display:flex;align-items:center;flex-wrap:wrap;gap:10px;background:#000;padding:16px 0;border-bottom:1px solid #57472d;margin:20px 0 34px}
button{font:inherit;background:#000;color:#eee5cf;border:1px solid #786243;border-radius:3px;padding:10px 18px;cursor:pointer}button:hover,button:focus-visible{border-color:#d4b777;outline:2px solid #d4b777;outline-offset:2px}button[aria-pressed=true]{background:#221b10;color:#f6d898;border-color:#d4b777}
#visible-count{margin-left:auto;font-size:14px;color:#c8bd9f}.run{margin:0 0 48px}.mode,.meta{color:#aca795;font-size:13px;margin:6px 0}.quiet{color:#d3cbb6;font-size:14px}.fail{color:#ffa68d}.evidence{margin:14px 0 20px;border:1px solid #3f3525;padding:13px 16px;line-height:1.5;font-size:14px}.evidence summary{cursor:pointer;color:#d4b777}.evidence p{max-width:1180px}.failure-list{color:#ffa68d;overflow-wrap:anywhere}
.gallery{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,380px),1fr));gap:20px}.card{margin:0;background:#000;border:1px solid #544630;min-width:0}.photo{display:block;line-height:0;background:#000}.photo:hover{outline:2px solid #b29150;outline-offset:-2px}.photo img{display:block;width:100%;height:auto}.card figcaption{padding:14px 16px;display:flex;flex-direction:column;gap:7px;line-height:1.35}.card strong{font-size:17px;font-weight:normal;color:#f0dbad}.card span{font-size:13px;color:#c9c0ab}.card small{font-size:11px;color:#8e887b;overflow-wrap:anywhere}.missing{padding:40px 20px;color:#ffa68d;min-height:190px;line-height:1.5}
a{color:#dbc18a}a:focus-visible{outline:2px solid #d4b777;outline-offset:3px}[hidden]{display:none!important}footer{color:#999180;font-size:13px;border-top:1px solid #3c3325;padding-top:18px;margin-top:30px}
@media(max-width:560px){main{padding-top:22px}.toolbar{gap:8px}button{flex:1;padding:10px 9px}#visible-count{width:100%;margin:2px 0 0}.gallery{gap:16px}.card figcaption{padding:12px}.meta{overflow-wrap:anywhere}}
"""

JS = """
const buttons=[...document.querySelectorAll('[data-filter]')];
const cards=[...document.querySelectorAll('.card')];
function filter(category){
  buttons.forEach(button=>button.setAttribute('aria-pressed',String(button.dataset.filter===category)));
  cards.forEach(card=>card.hidden=category!=='all'&&card.dataset.category!==category);
  document.querySelectorAll('.run').forEach(run=>run.hidden=![...run.querySelectorAll('.card')].some(card=>!card.hidden));
  const visible=cards.filter(card=>!card.hidden).length;
  document.getElementById('visible-count').textContent=visible+' of '+cards.length+' recorded images';
}
buttons.forEach(button=>button.addEventListener('click',()=>filter(button.dataset.filter)));
filter('all');
"""


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reports', nargs='+', type=Path, required=True, help='Completed menu capture Report.json files.')
    parser.add_argument('--consent', nargs='*', type=Path, default=[], help='Optional startup consent reports.')
    parser.add_argument('--output', type=Path, required=True, help='Output Review.html; screenshot files remain in place.')
    args = parser.parse_args()
    output = args.output.resolve()
    groups, recorded, available = [], 0, 0
    for report, consent in [(path, False) for path in args.reports] + [(path, True) for path in args.consent]:
        group, count, present = load_group(report.resolve(), output, consent)
        groups.append(group)
        recorded += count
        available += present
    created = datetime.now(timezone.utc).isoformat(timespec='seconds')
    filters = ''.join(f'<button type="button" data-filter="{key}" aria-pressed="{str(key == "all").lower()}">{label}</button>'
                      for key, label in (('all', 'All menus'), ('characters', 'Characters'), ('results', 'Results'), ('other', 'Other')))
    page = (f'<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">'
            f'<title>Chronicles of Styx · Menu review</title><style>{CSS}</style></head><body><main>'
            f'<h1>Chronicles of Styx · Menu review</h1><p class="intro">{recorded} recorded images from {len(groups)} capture runs; '
            f'{available} original PNGs are available. Tap any photograph to open its full-size original.</p>'
            '<p class="notice">Assertion counts belong to each report. Repeated checks across images or runs are not unique tests. '
            'These screenshots use isolated review fixtures; their damage, gear and progression values are not measured playtest balance.</p>'
            f'<nav class="toolbar" aria-label="Filter menus">{filters}<span id="visible-count" role="status" aria-live="polite"></span></nav>'
            f'{"".join(groups)}<footer>Gallery generated {escape(created)}. Original screenshots and reports are linked without modification. '
            'Coverage and limits remain visible in each run; screenshot presence does not imply visual approval.</footer>'
            f'</main><script>{JS}</script></body></html>')
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(page, encoding='utf-8')
    print(json.dumps({'output': str(output), 'runs': len(groups), 'recorded_screenshots': recorded,
                      'available_pngs': available, 'missing_or_invalid_pngs': recorded - available}))


if __name__ == '__main__':
    main()
