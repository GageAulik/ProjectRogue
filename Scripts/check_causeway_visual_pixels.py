"""Verify red enemy bars in untouched Causeway fixture PNGs; never edits images."""
import argparse
import json
import math
from pathlib import Path

from PIL import Image


parser = argparse.ArgumentParser()
parser.add_argument("--report", type=Path, required=True, help="Completed visual Report.json")
parser.add_argument("--output", type=Path, help="Defaults to PixelChecks.json beside Report.json")
args = parser.parse_args()
report = json.loads(args.report.read_text(encoding="utf-8-sig"))
folder = args.report.parent
output = args.output or folder / "PixelChecks.json"
if output.exists():
    raise SystemExit(f"Preserve previous evidence: choose a new output path ({output})")
if not report.get("scenes") or len(report["scenes"]) != len(report.get("screenshots", [])):
    raise SystemExit("A completed fixture with projected scene metadata is required")
fixture_passed = report.get("failures", 1) == 0

scenes = []
failures = []
for scene in report["scenes"]:
    screenshot = folder / scene["screenshot"]
    with Image.open(screenshot) as source:
        image = source.convert("RGB")
    if image.size != (report["width"], report["height"]):
        failures.append(f"Unexpected screenshot dimensions: {screenshot.name}")
    pixels = image.load()
    bars = []
    for expected in scene["expectedEnemyBars"]:
        edge = int(expected["edge"])
        x, y = int(expected["x"]) + edge, int(expected["y"]) + edge
        width = int(expected["fillWidth"])
        height = int(expected["height"]) - edge * 2
        # The fixture already rejects partially clipped bars. Clamp defensively
        # so malformed metadata cannot make out-of-frame pixels look valid.
        box = (max(0, x), max(0, y), min(image.width, x + width), min(image.height, y + height))
        colors = [pixels[cx, cy] for cy in range(box[1], box[3]) for cx in range(box[0], box[2])]
        red = sum(r >= 110 and r > g * 2 and r > b * 2 and g < 100 and b < 100 for r, g, b in colors)
        fraction = red / len(colors) if colors else 0
        left, right = int(expected["x"]), int(expected["x"] + expected["width"] - 1)
        border = [pixels[cx, cy] for cy in range(max(0, y), min(image.height, y + height))
                  for cx in (left, right) if 0 <= cx < image.width]
        dark = sum(max(rgb) < 80 for rgb in border)
        dark_fraction = dark / len(border) if border else 0
        visible_bar = fraction >= 0.6 and dark_fraction >= 0.75
        bars.append({**expected, "samplePixels": len(colors), "redPixels": red,
                     "redFraction": round(fraction, 4), "visibleRedFill": fraction >= 0.6,
                     "borderPixels": len(border), "darkBorderPixels": dark,
                     "darkBorderFraction": round(dark_fraction, 4), "visibleBar": visible_bar})
    visible = [bar for bar in bars if bar["visibleBar"]]
    is_crowd = "Crowd" in scene["name"]
    is_roster = 1 <= scene.get("index", 0) <= 18
    is_flush_probe = "Flush-Boundary" in scene["name"]
    ordinary = any(bar["kind"] < 37 for bar in visible)
    champion = any(37 <= bar["kind"] <= 40 for bar in visible)
    boss = any(bar["kind"] == 41 for bar in visible)
    # The crowded checks require all three roles and broad coverage, without
    # treating one legitimately overlapped bar as proof the entire HUD failed.
    passed = not is_crowd or (len(visible) >= max(3, math.ceil(len(bars) * 0.8)) and ordinary and champion and boss)
    if not passed:
        failures.append(f"Crowded screenshot lacks sufficient actual red bars: {scene['name']}")
    if is_roster and (not bars or len(visible) != len(bars)):
        passed = False
        failures.append(f"Roster screenshot lacks a distinct overhead bar: {scene['screenshot']}")
    if is_flush_probe and len(visible) < 2:
        passed = False
        failures.append(f"Flush-boundary probe lacks both actual overhead bars: {scene['screenshot']}")
    scenes.append({"name": scene["name"], "screenshot": scene["screenshot"],
                   "expectedBars": len(bars), "visibleRedBars": len(visible),
                   "ordinaryVisible": ordinary, "championVisible": champion, "bossVisible": boss,
                   "requiredCrowdCheck": is_crowd, "requiredRosterCheck": is_roster,
                   "requiredFlushProbeCheck": is_flush_probe, "passed": passed, "bars": bars})

result = {
    "passed": not failures and fixture_passed,
    "fixturePassed": fixture_passed,
    "fixtureFailures": report.get("failures"),
    "pixelChecksPassed": not failures,
    "failures": failures,
    "width": report["width"],
    "height": report["height"],
    "scenesChecked": len(scenes),
    "crowdScenesChecked": sum(scene["requiredCrowdCheck"] for scene in scenes),
    "rosterScenesChecked": sum(scene["requiredRosterCheck"] for scene in scenes),
    "expectedBars": sum(scene["expectedBars"] for scene in scenes),
    "visibleRedBars": sum(scene["visibleRedBars"] for scene in scenes),
    "method": "At least 60% red-dominant pixels inside the expected partial red fill and 75% dark side-border pixels. "
              "Side borders distinguish the compact overhead bar from a larger overlapping boss HUD fill. "
              "Crowded views require at least 80% of projected bars plus ordinary, champion and boss roles. "
              "The 18 roster poses require every projected bar, and the flush-boundary probe requires both small enemy bars. "
              "Other scenes report coverage without asserting unobstructed bars. Whole offscreen bars are omitted by the fixture.",
    "limitations": "Pixel checks detect actual HUD fill but do not replace visual review of placement, overlap, art or architecture.",
    "scenes": scenes,
}
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
print(json.dumps({key: value for key, value in result.items() if key != "scenes"}, indent=2))
print(f"Report: {output}")
raise SystemExit(0 if result["passed"] else 1)
