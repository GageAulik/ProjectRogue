"""Prepare the original generated menu depth planes on one coarse RGBA grid.

Generated originals are never overwritten. This is deterministic nearest-grid
sampling, palette simplification, alpha cleanup and documented canvas padding.
It does not generate or replace the artwork with code-drawn scenery.
"""
from pathlib import Path
import hashlib
import json
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource/MainMenu'
NATIVE = (768, 432)
DEPTH_NAMES = ('Atmosphere', 'FarRuins', 'MidCliffs', 'NearTerrain', 'Foreground', 'Smoke')


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def rgba_measurements(image):
    histogram = image.getchannel('A').histogram()
    total = image.width * image.height
    return dict(alpha_min=min(i for i, count in enumerate(histogram) if count),
                alpha_max=max(i for i, count in enumerate(histogram) if count),
                transparent_pixels=histogram[0], opaque_pixels=histogram[255],
                partial_pixels=sum(histogram[1:255]),
                coverage_fraction=round((total - histogram[0]) / total, 6),
                occupied_bounds=list(image.getchannel('A').getbbox() or (0, 0, 0, 0)))


def main():
    before = {p.name: digest(p) for p in ART.glob('*-Source.png')}
    original = Image.open(ART / 'Scene-Source.png').convert('RGB')
    # Reserve eight swatches for the authored molten highlights so an area-
    # weighted atmospheric palette does not desaturate the small lava channels.
    base_palette = original.quantize(colors=40, method=Image.Quantize.MEDIANCUT,
                                     dither=Image.Dither.NONE)
    hot_pixels = []
    for lava_source in ('NearTerrain', 'MidCliffs'):
        sample = Image.open(ART / (lava_source + '-Source.png')).convert('RGBA')
        hot_pixels.extend((r, g, b) for r, g, b, a in sample.getdata()
                          if a >= 128 and r >= 170 and g >= 38 and r > g + 35 and g > b + 15)
    hot_sample = Image.new('RGB', (len(hot_pixels), 1))
    hot_sample.putdata(hot_pixels)
    hot_palette = hot_sample.quantize(colors=8, method=Image.Quantize.MEDIANCUT,
                                     dither=Image.Dither.NONE)
    palette = Image.new('P', (1, 1))
    swatches = base_palette.getpalette()[:120] + hot_palette.getpalette()[:24]
    palette.putpalette(swatches + [0] * (768 - len(swatches)))
    records = []
    images = {}
    for name in DEPTH_NAMES:
        source = ART / (name + '-Source.png')
        raw = Image.open(source).convert('RGBA')
        native = raw.resize(NATIVE, Image.Resampling.NEAREST)
        rgb = native.convert('RGB').quantize(palette=palette, dither=Image.Dither.NONE).convert('RGB')
        alpha = native.getchannel('A')
        if name == 'Atmosphere':
            alpha = Image.new('L', NATIVE, 255)
        elif name == 'Smoke':
            # Preserve the generated translucent geometry with a deliberately
            # small number of coarse opacity levels; runtime applies soft gain.
            alpha = alpha.point(lambda a: 0 if a <= 20 else min(224, ((a + 15) // 32) * 32))
        else:
            # The built-in tool supplies true alpha, but makes most interiors
            # 254 instead of 255. Reject only weak fringe, then make art opaque.
            alpha = alpha.point(lambda a: 255 if a >= 128 else 0)
        native = rgb.convert('RGBA')
        native.putalpha(alpha)
        offset = [0, 80] if name == 'MidCliffs' else [0, 0]
        if any(offset):
            # Extra upper overscan margin keeps the complete pediment visible
            # even under cover scaling in a 3440x1440 ultrawide viewport.
            padded = Image.new('RGBA', NATIVE, (0, 0, 0, 0))
            padded.alpha_composite(native, tuple(offset))
            native = padded
        pixels = list(native.getdata())
        native.putdata([(r, g, b, a) if a else (0, 0, 0, 0) for r, g, b, a in pixels])
        output = ART / (name + '.png')
        native.save(output)
        images[name] = native
        records.append(dict(name=name, generated_source=source.name,
                            generated_dimensions=list(raw.size), source_sha256=digest(source),
                            prompt=name + '-Prompt.txt', production_source=output.name,
                            production_sha256=digest(output), native_dimensions=list(NATIVE),
                            native_translation=offset, palette_colors=48,
                            asset='/Game/Art/MainMenu/T_MainMenu_' + name,
                            **rgba_measurements(native)))
    for glow_name, parent in (('LavaGlow', 'NearTerrain'), ('MidLavaGlow', 'MidCliffs')):
        terrain = images[parent]
        glow = Image.new('RGBA', NATIVE, (0, 0, 0, 0))
        pixels = []
        for r, g, b, a in terrain.getdata():
            hot = a > 0 and r >= 170 and g >= 38 and r > g + 35 and g > b + 15
            pixels.append((r, g, b, 255) if hot else (0, 0, 0, 0))
        glow.putdata(pixels)
        output = ART / (glow_name + '.png')
        glow.save(output)
        images[glow_name] = glow
        records.append(dict(name=glow_name, generated_source=parent + '-Source.png',
                            source_sha256=digest(ART / (parent + '-Source.png')),
                            production_source=output.name, production_sha256=digest(output),
                            native_dimensions=list(NATIVE), native_translation=[0, 0],
                            emission_parent=parent,
                            processing='Exact production terrain hot pixels only; no painted or expanded glow.',
                            asset='/Game/Art/MainMenu/T_MainMenu_' + glow_name,
                            **rgba_measurements(glow)))
    composite = images['Atmosphere'].copy()
    for name in ('FarRuins', 'MidCliffs', 'NearTerrain', 'Foreground'):
        composite.alpha_composite(images[name])
    smoke = images['Smoke'].copy()
    smoke.putalpha(smoke.getchannel('A').point(lambda a: round(a * .16)))
    composite.alpha_composite(smoke)
    composite.save(ART / 'Composed-Native-Preview.png')
    composite.resize((1920, 1080), Image.Resampling.NEAREST).save(ART / 'Composed-1920-Preview.png')
    for width, height in ((1600, 900), (1920, 1080), (3440, 1440)):
        scale = max(width / NATIVE[0], height / NATIVE[1]) * 1.12
        cover = composite.resize((round(NATIVE[0] * scale), round(NATIVE[1] * scale)),
                                 Image.Resampling.NEAREST)
        left, top = (cover.width - width) // 2, (cover.height - height) // 2
        cover.crop((left, top, left + width, top + height)).save(ART / f'Cover-{width}x{height}-Preview.png')
    assert before == {p.name: digest(p) for p in ART.glob('*-Source.png')}
    manifest = dict(tool='built-in image_gen', reference_use='Composition and motion only; no reference-game pixels imported.',
                    original_scene='Scene-Source.png', original_scene_prompt='Scene-Prompt.txt',
                    original_scene_sha256=before['Scene-Source.png'], original_hashes=before,
                    native_dimensions=list(NATIVE), texture_sampling='Nearest, no mipmaps, RGBA, clamp, never stream.',
                    generation_workflow='Original coherent source scene, followed by separate imagegen depth-plane extraction and hidden-base reconstruction.',
                    processing='Nearest native-grid sampling, shared 48-color palette without dithering, real alpha fringe threshold, documented MidCliffs upper overscan padding.',
                    textures=records,
                    review='Native composite and simulated 1.12 cover framing at 1600x900,1920x1080,3440x1440. Actual game rendering remains required.')
    (ART / 'MainMenu-Manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(native_dimensions=list(NATIVE), sources_unchanged=True,
                          textures=[dict(name=r['name'], alpha_bounds=r['occupied_bounds'],
                                         transparent=r['transparent_pixels'], partial=r['partial_pixels']) for r in records])))


if __name__ == '__main__':
    main()
