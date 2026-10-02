"""Build a separate Causeway refinement review from completed, untouched evidence.

Run only after both final visual runs and their PixelChecks.json files complete.
The original MourningCauseway/Final review and all source images are preserved.
"""
import argparse
import html
import json
import os
import re
from pathlib import Path
from urllib.parse import quote


PROJECT = Path(__file__).resolve().parents[1]
RUNS = PROJECT / "Saved/Validation/MourningCauseway/Runs"
OUT = PROJECT / "Saved/Validation/CausewayRefinement"
DESTINATION = OUT / "Review.html"


def label(value):
    if not re.fullmatch(r"[A-Za-z0-9_-]+", value):
        raise argparse.ArgumentTypeError("Use a validation run label, without path separators")
    return value


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--native", type=label, default="RefinementNative03")
parser.add_argument("--after-1600", type=label, default="Refinement1600-03")
parser.add_argument("--after-1920", type=label, default="Refinement1920-01")
parser.add_argument("--before-1600", type=label, default="Visual1600-03")
parser.add_argument("--before-1920", type=label, default="Visual1920-02")
args = parser.parse_args()


def read(path):
    if not path.is_file():
        raise SystemExit(f"Required completed evidence is missing: {path}")
    try:
        return json.loads(path.read_text(encoding="utf-8-sig"))
    except (ValueError, OSError) as error:
        raise SystemExit(f"Cannot read completed evidence {path}: {error}") from error


def href(path):
    return quote(os.path.relpath(path, OUT).replace("\\", "/"), safe="/.-")


def escape(value):
    return html.escape(str(value), quote=True)


def image(path, title, eager=False):
    return (f'<a class="image-link" href="{href(path)}" target="_blank" rel="noopener">'
            f'<img src="{href(path)}" alt="{escape(title)}" loading="{"eager" if eager else "lazy"}" '
            f'width="1600" height="900"></a>')


def visual(run, width, final=False):
    folder = RUNS / run / "User/Saved/Validation/MourningCauseway/Visual" / run
    report_path = folder / "Report.json"
    report = read(report_path)
    height = 900 if width == 1600 else 1080
    expected = 47 if final else 25
    if report.get("failures") or (report.get("width"), report.get("height")) != (width, height):
        raise SystemExit(f"Failed visual fixture or wrong dimensions: {report_path}")
    shots = report.get("screenshots", [])
    if len(shots) != expected:
        raise SystemExit(f"Expected {expected} completed screenshots: {report_path}")
    for shot in shots:
        path = folder / shot
        if path.parent != folder or not path.is_file() or path.stat().st_size < 1024:
            raise SystemExit(f"Missing or invalid screenshot: {path}")
    result = {"label": run, "folder": folder, "reportPath": report_path,
              "report": report, "width": width, "height": height}
    if final:
        scenes = report.get("scenes", [])
        if len(scenes) != 47 or [scene.get("screenshot") for scene in scenes] != shots:
            raise SystemExit(f"Incomplete or mismatched scene metadata: {report_path}")
        pixels_path = folder / "PixelChecks.json"
        pixels = read(pixels_path)
        if not pixels.get("passed") or pixels.get("scenesChecked") != 47:
            raise SystemExit(f"Actual screenshot bar checks have not passed: {pixels_path}")
        if (pixels.get("width"), pixels.get("height")) != (width, height):
            raise SystemExit(f"Pixel-check resolution does not match its capture: {pixels_path}")
        if [entry.get("screenshot") for entry in pixels.get("scenes", [])] != shots:
            raise SystemExit(f"Pixel checks belong to different screenshots: {pixels_path}")
        # Do not report the original red-only checker as distinct-bar evidence.
        if any("visibleBar" not in bar for scene in pixels["scenes"] for bar in scene["bars"]):
            raise SystemExit(f"Run the current border-aware screenshot checker first: {pixels_path}")
        result.update(scenes=scenes, pixels=pixels, pixelsPath=pixels_path)
    return result


native_path = RUNS / args.native / "Report/index.json"
native = read(native_path)
if any(native.get(key, 1) for key in ("failed", "notRun", "inProcess")):
    raise SystemExit(f"Native validation has not completed successfully: {native_path}")
if not native.get("tests") or any(test.get("state") != "Success" for test in native["tests"]):
    raise SystemExit(f"Native validation contains an unresolved test: {native_path}")
native_count = native["succeeded"] + native.get("succeededWithWarnings", 0)
native_warnings = sum(test.get("warnings", 0) for test in native["tests"])
pairs = [(visual(args.before_1600, 1600), visual(args.after_1600, 1600, True)),
         (visual(args.before_1920, 1920), visual(args.after_1920, 1920, True))]

ROSTER = ["Hoplite, Arbalist and Keres", "Idol, Chain Bearer and Colossus",
          "Seer, Marshal and Cantor", "Executioner, Titan and Hierophant",
          "Four Power Scroll champions", "Aeacus"]
SCENE_TITLES = {19: "Western chalice", 20: "Eastern chalice", 21: "Funeral Procession",
                22: "Dense experience field", 23: "Lit memorial brazier", 24: "Causeway end",
                25: "Last Passage crowd", 26: "Northern bridge edge and arch supports",
                27: "Southern bridge edge", 28: "Northern court transition", 29: "Southern court transition",
                30: "Western end cap", 31: "Eastern end cap", 32: "Western north-side break",
                33: "Western south-side break", 34: "Central north-side break", 35: "Eastern south-side break",
                36: "Eastern north-side break", 37: "Northern streamed join", 38: "Southern streamed join",
                39: "Damaged crowd at the northern wall", 40: "Damaged crowd at the southern wall",
                41: "Damaged crowd at the northern court", 42: "Damaged crowd at the western end",
                43: "Northern join after leaving and returning", 44: "Crowd movement after 0.25 seconds",
                45: "Crowd movement after 0.75 seconds", 46: "Northern join after a world rebase",
                47: "Actors and a hostile warning at the legal boundary"}


def title(number):
    return (f'{ROSTER[(number - 1) // 3]} · {("Idle", "Warning", "Release")[(number - 1) % 3]}'
            if number <= 18 else SCENE_TITLES[number])


def shot(run, number):
    return run["folder"] / run["report"]["screenshots"][number - 1]


def evidence_links(after):
    return (f'<a href="{href(after["reportPath"])}">Scene checks and measurements</a> · '
            f'<a href="{href(after["pixelsPath"])}">Actual bar pixel checks</a>')


def metrics(after, number):
    scene = after["scenes"][number - 1]
    timing = scene["timing"]
    batches = scene["sceneryBatches"]
    return (f'<tr><th scope="row">{number:02d} · {escape(title(number))}</th>'
            f'<td>{scene["activeChunks"]}</td><td>{scene["activePieces"]}</td>'
            f'<td>{len(batches)}</td><td>{sum(batch["instances"] for batch in batches):,}</td>'
            f'<td>{timing["arenaRefreshMedianMs"]:.3f} / {timing["arenaRefreshP95Ms"]:.3f} ms</td>'
            f'<td>{timing.get("frameIntervalMedianMs", 0):.2f} / {timing.get("frameIntervalP95Ms", 0):.2f} ms</td></tr>')


capture_count = sum(len(after["report"]["screenshots"]) for _, after in pairs)
check_count = sum(after["report"]["checks"] for _, after in pairs)
bar_count = sum(after["pixels"]["visibleRedBars"] for _, after in pairs)
projected_count = sum(after["pixels"]["expectedBars"] for _, after in pairs)
parts = [r'''<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mourning Causeway · Refinement review</title>
<style>
:root{color-scheme:dark;--bg:#10191b;--panel:#1b292b;--line:#3c5051;--text:#e2e8e5;--muted:#abc0bc;--gold:#d7bc83;--green:#a4d7bd}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--text);font:16px/1.6 system-ui,sans-serif}
main{max-width:1600px;margin:auto;padding:40px 34px 64px}h1,h2,h3{line-height:1.18;font-weight:550}h1,h2{font-family:Georgia,serif;color:var(--gold)}h1{font-size:clamp(36px,4vw,58px);margin:8px 0 14px}h2{font-size:30px;margin:48px 0 14px}h3{font-size:19px;margin:0 0 10px}p{max-width:1000px}.eyebrow{letter-spacing:.15em;text-transform:uppercase;font-size:12px;color:var(--muted)}.lead{font-size:20px;color:#c8d5d1}.muted,.caption-note{color:var(--muted)}a{color:#a8d6da;text-underline-offset:3px}.cards{display:grid;grid-template-columns:repeat(4,1fr);gap:14px;margin:30px 0}.card{background:var(--panel);padding:18px 20px;border:1px solid var(--line);border-radius:9px}.card strong{font-size:29px;font-weight:550;line-height:1.2;display:block;color:var(--green)}.card span{display:block;color:var(--muted);font-size:14px}.toolbar{display:flex;flex-wrap:wrap;gap:9px;align-items:center;margin:18px 0}.toolbar-label{color:var(--muted);margin-right:8px}button{font:inherit;font-size:14px;border:1px solid #657775;background:#213032;color:var(--text);border-radius:6px;padding:8px 15px;cursor:pointer}button[aria-pressed=true]{border-color:var(--gold);background:#514833;color:#fff2d8}button:hover{border-color:#dfd8bd}button:focus-visible,a:focus-visible,summary:focus-visible{outline:3px solid #98e7db;outline-offset:4px}[hidden]{display:none!important}.comparison{display:grid;grid-template-columns:1fr 1fr;gap:16px}.comparison[data-mode=before],.comparison[data-mode=after]{grid-template-columns:1fr}.comparison[data-mode=before] .after,.comparison[data-mode=after] .before{display:none}figure{margin:0;background:var(--panel);border:1px solid var(--line);border-radius:8px;overflow:hidden}figcaption{padding:13px 16px;font-size:15px}figcaption strong{display:block;font-weight:600}.image-link{display:block;background:#090f10}.image-link img{display:block;width:100%;height:auto;aspect-ratio:16/9;image-rendering:pixelated}.tag{font-size:11px;letter-spacing:.1em;text-transform:uppercase;color:var(--gold)}.featured,.gallery{display:grid;grid-template-columns:1fr 1fr;gap:20px}.caption-note{display:block;font-size:13px;margin-top:4px}.gallery{gap:14px}.gallery figcaption{font-size:14px}.gallery-label{display:flex;gap:12px;align-items:baseline}.gallery-label b{font-size:12px;color:var(--gold)}details{margin:25px 0;border-top:1px solid var(--line);padding-top:18px}summary{cursor:pointer;font-size:20px;color:var(--gold)}.table-wrap{overflow-x:auto;margin-top:18px}table{border-collapse:collapse;width:100%;font-size:14px}th,td{text-align:left;border-bottom:1px solid var(--line);padding:11px 12px;vertical-align:top}thead th{font-size:12px;color:var(--muted);font-weight:500}tbody th{font-weight:450;min-width:260px}td{white-space:nowrap}.note{border-left:3px solid #8aa6a1;padding:4px 0 4px 18px;color:var(--muted);margin:22px 0}.foot{font-size:13px;color:var(--muted);border-top:1px solid var(--line);padding-top:18px;margin-top:42px}.legend{display:flex;gap:16px;flex-wrap:wrap;color:var(--muted);font-size:13px}
@media(max-width:850px){main{padding:25px 18px}.cards{grid-template-columns:1fr 1fr}.comparison,.featured,.gallery{grid-template-columns:1fr}.card strong{font-size:24px}h2{font-size:26px}}
@media print{[hidden]{display:block!important}button,.toolbar{display:none}.image-link img{break-inside:avoid}body{background:#fff;color:#111}details>*{display:block}main{padding:0}.card,figure{background:#fff}h1,h2,h3,a{color:#111}}
</style></head><body><main>
<div class="eyebrow">Chronicles of Styx · Chapter III</div>
<h1>The Mourning Causeway</h1>
<p class="lead">Refined stone edges, visible bridge supports and enemy health bars at the normal gameplay camera.</p>
<p class="muted">Compare the same bridge-end scene, then inspect both sides, courts, broken edges, streamed joins and crowded combat. Open any image for its untouched full-resolution capture.</p>
''']
parts.append(f'<div class="cards"><div class="card"><strong>{native_count}</strong><span>native tests passed · {native_warnings} warnings</span></div>'
             f'<div class="card"><strong>{capture_count}</strong><span>new game captures · two resolutions</span></div>'
             f'<div class="card"><strong>{check_count:,}</strong><span>fixture checks passed</span></div>'
             f'<div class="card"><strong>{bar_count} / {projected_count}</strong><span>distinct bars found across all views</span></div></div>')
parts.append('<p class="note">The bar total includes dense crowds partly covered by other bars or interface panels. Required roster, boundary and mixed-crowd checks must pass separately; the total is not a claim that every bar is unobstructed.</p>')
parts.append('<div class="toolbar" aria-label="Review resolution"><span class="toolbar-label">Capture resolution</span>'
             '<button class="resolution" data-width="1600" aria-pressed="true">1600 × 900</button>'
             '<button class="resolution" data-width="1920" aria-pressed="false">1920 × 1080</button></div>')
parts.append('<h2>Same scene, before and after</h2><p>Scene 24 uses the original bridge-end location and the unchanged gameplay camera. Resolution is matched within each comparison.</p>'
             '<div class="toolbar" aria-label="Comparison layout"><span class="toolbar-label">View</span>'
             '<button class="comparison-mode" data-mode="side" aria-pressed="true">Side by side</button>'
             '<button class="comparison-mode" data-mode="before" aria-pressed="false">Before</button>'
             '<button class="comparison-mode" data-mode="after" aria-pressed="false">After</button></div>')
for before, after in pairs:
    hidden = " hidden" if after["width"] == 1920 else ""
    parts.append(f'<div class="resolution-panel" data-width="{after["width"]}"{hidden}><div class="comparison" data-mode="side">')
    for kind, run in (("before", before), ("after", after)):
        parts.append(f'<figure class="{kind}">{image(shot(run, 24), f"{kind.title()} · Causeway end", True)}'
                     f'<figcaption><span class="tag">{kind}</span><strong>Causeway end · {run["width"]} × {run["height"]}</strong>'
                     f'<span class="caption-note">{escape(run["label"])} · same scene 24</span></figcaption></figure>')
    parts.append('</div></div>')

FEATURES = {26: "Inspect the continuous parapet, slab thickness, open arches and the depths below.",
            29: "Check the corner and court return against the paving and playable floor.",
            40: "Ordinary enemies, a champion and Aeacus have damaged health bars beside the southern wall.",
            47: "The hero stands at its legal 24-unit clearance; small enemies and a real attack warning probe the foreground edge."}
parts.append('<h2>Featured checks</h2>')
for _, after in pairs:
    hidden = " hidden" if after["width"] == 1920 else ""
    parts.append(f'<div class="featured resolution-panel" data-width="{after["width"]}"{hidden}>')
    for number, explanation in FEATURES.items():
        parts.append(f'<figure>{image(shot(after, number), title(number))}<figcaption><span class="tag">Scene {number:02d}</span>'
                     f'<strong>{escape(title(number))}</strong><span class="caption-note">{escape(explanation)}</span></figcaption></figure>')
    parts.append('</div>')

parts.append('<h2>Validation and current scenery measurements</h2>'
             f'<p><a href="{href(native_path)}">{escape(args.native)}: {native_count} passing native tests</a>. '
             'The screenshot checks sample both the red fill and dark side borders of each compact health bar, avoiding false positives from the larger boss interface.</p>')
for _, after in pairs:
    hidden = " hidden" if after["width"] == 1920 else ""
    pixels = after["pixels"]
    parts.append(f'<div class="resolution-panel" data-width="{after["width"]}"{hidden}>'
                 f'<p><strong>{after["width"]} × {after["height"]}</strong> · {after["report"]["checks"]} fixture checks · '
                 f'{pixels["visibleRedBars"]}/{pixels["expectedBars"]} distinct bars · '
                 f'{pixels["rosterScenesChecked"]} roster scenes and {pixels["crowdScenesChecked"]} mixed-crowd scenes passed.</p>'
                 f'<p>{evidence_links(after)}</p><div class="table-wrap"><table><thead><tr><th>Scene</th><th>Loaded chunks</th>'
                 '<th>Scenery components</th><th>Instance batches</th><th>Stone instances</th>'
                 '<th>CPU refresh median / p95</th><th>Frame interval median / p95</th></tr></thead><tbody>')
    for number in (24, 26, 29, 40, 47):
        parts.append(metrics(after, number))
    parts.append('</tbody></table></div></div>')
parts.append('<p class="note">These are current-scene snapshots. Each CPU sample covers 16 synchronous scenery and streaming refresh calls; frame intervals include rendering and pacing while actors are frozen. Desktop load is uncontrolled. No historical frame-time baseline was collected, and these values do not establish live-combat FPS, GPU cost or a performance improvement.</p>')

parts.append('<h2>All captures</h2><p>Each resolution includes the original 25 scenes and 22 additional edge, crowd, motion and streaming checks. The two short motion samples advance actual enemy updates before freezing the image.</p>')
for _, after in pairs:
    parts.append(f'<details><summary>{after["width"]} × {after["height"]} · all 47 scenes</summary>'
                 f'<p>{evidence_links(after)}</p><div class="gallery">')
    for number in range(1, 48):
        parts.append(f'<figure>{image(shot(after, number), title(number))}<figcaption><span class="gallery-label">'
                     f'<b>{number:02d}</b><span>{escape(title(number))}</span></span></figcaption></figure>')
    parts.append('</div></details>')
previous = PROJECT / "Saved/Validation/MourningCauseway/Final/Review.html"
parts.append('<h2>What this review establishes</h2><p>The reports verify the fixed-camera capture scenes, production enemy bars, imported instancing materials, visual-only architecture and the tested floor, streaming and combat behavior. The images support inspection of alignment, edge treatment, depth, actor overlap and hostile warning visibility.</p>'
             '<p class="muted">The captures are an isolated editor fixture with a transient profile. They are not a complete expedition playtest or a shipping-package test. Frozen poses and two short movement samples do not prove continuous animation or sustained combat performance.</p>'
             f'<p class="foot">Original evidence remains available in the <a href="{href(previous)}">previous Causeway review</a>. '
             'This page references original PNGs; it does not crop, repaint or replace them.</p>')
parts.append(r'''</main><script>
document.querySelectorAll('.resolution').forEach(button=>button.addEventListener('click',()=>{
  const width=button.dataset.width;
  document.querySelectorAll('.resolution').forEach(item=>item.setAttribute('aria-pressed',String(item===button)));
  document.querySelectorAll('.resolution-panel').forEach(panel=>panel.hidden=panel.dataset.width!==width);
}));
document.querySelectorAll('.comparison-mode').forEach(button=>button.addEventListener('click',()=>{
  document.querySelectorAll('.comparison-mode').forEach(item=>item.setAttribute('aria-pressed',String(item===button)));
  document.querySelectorAll('.comparison').forEach(panel=>panel.dataset.mode=button.dataset.mode);
}));
</script></body></html>''')
OUT.mkdir(parents=True, exist_ok=True)
DESTINATION.write_text("\n".join(parts), encoding="utf-8")
print(json.dumps({"review": str(DESTINATION), "nativePassed": native_count,
                  "captures": capture_count, "fixtureChecks": check_count,
                  "distinctBars": bar_count, "projectedBars": projected_count,
                  "visualLabels": [after["label"] for _, after in pairs]}, indent=2))
