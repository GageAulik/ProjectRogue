"""Original direct-native merchant wood/cloth; no generated-image edits."""
from pathlib import Path
from PIL import Image, ImageDraw
import json, hashlib, random, math
ART = Path(__file__).resolve().parents[1] / 'ArtSource/LobbyRestart/ApprovedConcept'
rng = random.Random(20261009)
rows = []
for name, kind in [('MerchantWood64', 'wood'), ('MerchantCloth64', 'cloth')]:
    image = Image.new('RGB', (64, 64))
    pixels = image.load()
    for y in range(64):
        for x in range(64):
            if kind == 'wood':
                variation = ((x // 3) * 13 + (y // 8) * 7) % 11 - 5
                color = tuple(max(0, value + variation) for value in (49, 34, 25))
                if x % 16 == 0: color = (26, 19, 16)
                if x % 16 == 1: color = (66, 46, 30)
            else:
                # Draw wandering folds directly on this64px grid.
                variation = round(8 * math.sin((x + 3 * math.sin(y / 11)) / 5) +
                                  4 * math.sin((x - y * .17) / 9))
                color = tuple(value + variation for value in (85, 62, 36))
                if (x + 2 * round(math.sin(y / 7))) % 27 in (0, 1): color = (59, 44, 29)
            pixels[x, y] = color
    if kind == 'cloth':
        draw = ImageDraw.Draw(image)
        for _ in range(8):
            x, y = rng.randrange(4, 58), rng.randrange(4, 58)
            draw.line((x, y, x + 2, y + 2), fill=(37, 31, 25), width=1)
    target = ART / (name + '.png')
    image.save(target)
    rows.append(dict(name=name, production=target.name,
        production_sha256=hashlib.sha256(target.read_bytes()).hexdigest(),
        native_dimensions=[64, 64],
        texture_asset='/Game/Art/LobbyRestart/ApprovedConcept/T_Approved' + name,
        srgb=True, wrap=True,
        provenance='Original direct-native code-authored grain/cloth; no projected structural lines'))
(ART / 'Merchant-Surface-Manifest.json').write_text(json.dumps(dict(textures=rows,
    seed=20261009, material_period_world=150, world_units_per_native_pixel=2.34375), indent=2) + '\n', encoding='utf-8')
