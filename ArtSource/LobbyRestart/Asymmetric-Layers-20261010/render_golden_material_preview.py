"""Static CPU render of the project's existing code-native Golden Light shaders.

This evaluates the analytic material equations for an art-review frame. It does
not repaint or modify any image. The actual Unreal materials remain unchanged.
"""
from pathlib import Path
from PIL import Image
import hashlib
import json
import math

ROOT = Path(__file__).parent
PROJECT = ROOT.parents[2]
SHADER = PROJECT / "Scripts/import_pixel_environment_materials.py"
CLOCK = 0.0
TINT = (1.0, 0.64, 0.13, 0.9)

def sat(x): return max(0.0, min(1.0, x))
def frac(x): return x - math.floor(x)
def step(edge, x): return 1.0 if x >= edge else 0.0
def smooth(a, b, x):
    value = sat((x-a)/(b-a))
    return value * value * (3 - 2 * value)
def srgb(value):
    return 12.92 * value if value <= 0.0031308 else 1.055 * value ** (1/2.4) - 0.055
RGB = tuple(round(srgb(c) * 255) for c in TINT[:3])

def descent(px, py):
    t = CLOCK * 6.2831853 / 8
    width = .38 + (.29 - .38) * py
    x = (px - .5) / width
    body = math.floor(sat(1 - abs(x)) * 4) / 4
    rays = step(.72, math.sin(px * 61 + math.sin(t) * .35)) * .14
    rays += step(.90, math.sin(px * 101 - math.sin(t+1) * .40)) * .16
    envelope = smooth(0, .09, py) * (1 - smooth(.88, 1, py))
    beam = body * (.10 + rays) * envelope * (.84 + .16 * math.sin(t+2))
    motes = 0.0
    for i in range(13):
        seed = frac(math.sin(i * 19.27 + 4) * 43758.54)
        xx = .22 + seed * .56
        yy = frac(py - CLOCK / 8 + seed)
        dx, dy = abs(px-xx), abs(yy-.5)
        motes += step(dx, .007) * step(dy, .010) * .32 * body * envelope
    return math.floor(sat(beam + motes) * 24) / 24

def ground(px, py):
    x, y = px * 2 - 1, py * 2 - 1
    radius = math.hypot(x, y)
    t = CLOCK * 6.2831853 / 8
    rings = step(abs(radius-.78), .024) * .62
    rings += step(abs(radius-.68), .018) * .28
    angle = math.atan2(y, x)
    ticks = step(.95, math.cos(angle*16)) * step(.69, radius) * step(radius, .77) * .65
    haze = math.floor(sat(1-radius) ** 2 * 5) / 5 * (.19 + .025 * math.sin(t))
    return sat(rings + ticks + haze)

records = []
for filename, size, kernel in [("GoldenRay.png", (72,160), descent), ("GoldenGround.png", (80,80), ground)]:
    width, height = size
    pixels = []
    for y in range(height):
        for x in range(width):
            alpha = round(sat(kernel((x+.5)/width, (y+.5)/height) * TINT[3]) * 255)
            pixels.append((*RGB, alpha) if alpha else (0,0,0,0))
    frame = Image.new("RGBA", size)
    frame.putdata(pixels)
    output = ROOT / filename
    frame.save(output)
    records.append(dict(file=filename, canvas=size, sha256=hashlib.sha256(output.read_bytes()).hexdigest(),
                        alpha_extrema=frame.getchannel("A").getextrema()))
metadata = dict(method="Static CPU evaluation of existing analytic material equations; no AI generation.",
    source_shader=str(SHADER.relative_to(PROJECT)), source_shader_sha256=hashlib.sha256(SHADER.read_bytes()).hexdigest(),
    runtime_reference="Saved/Validation/FractionalAscensions-20261006/Baseline/Source/RogueSanctuaryScenery.cpp",
    time_seconds=CLOCK, tint_linear_rgba=TINT, color_encoding="sRGB PNG; alpha is linear opacity",
    materials=["/Game/Art/SanctuaryUpgrades/M_GoldenDescent", "/Game/Art/SanctuaryUpgrades/M_GoldenGround"],
    service_id="DifficultyLight", output=records,
    limits="Static art-review frame. Does not reproduce Unreal scene tonemapping, dynamic lighting, or animation. Reuse original looping materials during editor implementation.")
(ROOT / "Golden-Light-Provenance.json").write_text(json.dumps(metadata, indent=2) + "\n")
print(json.dumps(records, indent=2))
