"""Selectively remove pale matte contamination from approved foliage edges.

The user's explicit permission covers this local sprite cleanup. Their later
instruction explicitly requests darkening all white pixels in affected foliage,
including interior pale paint. Atlas dimensions, UVs and anchors are preserved.
"""
from pathlib import Path
import hashlib
import json
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / '.tools/art'))
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as ndi

ART = ROOT / 'ArtSource/Environment/Revision02'
SELECTED = {0: 'Olive tree', 1: 'Cypress', 6: 'Shrub', 10: 'Left branch',
            11: 'Right branch', 12: 'Ivy', 13: 'Canopy'}


def white_or_pale(rgb):
    return ((rgb.mean(2) > 130.) & ((rgb.max(2)-rgb.min(2)) < 90.)) | \
           ((rgb.min(2) > 110.) & (rgb.max(2) > 160.))


def clean_cell(cell, darken_pale=True):
    rgb = cell[:, :, :3].astype(np.float64)
    alpha = cell[:, :, 3].astype(np.float64)
    chroma = rgb.max(2) - rgb.min(2)
    # Only the outer two pixels can change. The source matte also contaminated
    # fully covered pixels immediately inside its initial binary cutout.
    # Nearby opaque paint is the local color reference, not a fixed dark tint.
    edge_distance = ndi.distance_transform_edt(alpha > 0)
    donor = (alpha == 255) & (edge_distance > 2.1) & (chroma >= 22) & (rgb.mean(2) < 205)
    distance, coordinates = ndi.distance_transform_edt(~donor, return_indices=True)
    foreground = rgb[coordinates[0], coordinates[1]]
    matte = np.full_like(rgb, 218.)
    direction = matte - foreground
    norm = (direction * direction).sum(2)
    mixing = ((rgb - foreground) * direction).sum(2) / np.maximum(norm, 1.)
    residual = np.linalg.norm(rgb - (foreground + direction * mixing[:, :, None]), axis=2)
    candidate = ((alpha > 0) & (edge_distance <= 2.1) & (distance <= 5.) &
                 (mixing > .12) & (mixing < .87) & (residual < 31.) &
                 (rgb[:, :, 2] - foreground[:, :, 2] > 17.))
    recovered = np.clip((rgb - mixing[:, :, None] * matte) /
                        np.maximum(1. - mixing[:, :, None], .13), 0., 255.)
    # Keep recognizable leaf color when local highlights make the estimate
    # noisy; reduce coverage only modestly so fine branches do not disappear.
    recovered = .7 * recovered + .3 * foreground
    result = cell.copy()
    result[:, :, :3][candidate] = np.rint(recovered[candidate]).astype(np.uint8)
    result[:, :, 3][candidate] = np.rint(alpha[candidate] *
        np.clip(1. - mixing[candidate] * .55, .52, 1.)).astype(np.uint8)
    # The first pass deliberately rejects extreme mixes. Those include the
    # brightest leftover matte flecks (some exceed the estimated matte RGB),
    # which are conspicuous on the shaded side of the olive and cypress.
    # Resolve those boundary flecks directly from nearby credible paint.
    current = result[:, :, :3].astype(np.float64)
    pale = (current.mean(2) > 130.) & ((current.max(2)-current.min(2)) < 65.)
    credible = (alpha == 255) & (edge_distance > 3.1) & ~pale
    credible_distance, credible_coordinates = ndi.distance_transform_edt(~credible, return_indices=True)
    color = current[credible_coordinates[0], credible_coordinates[1]]
    thin_distance, thin_coordinates = ndi.distance_transform_edt(~((alpha > 0) & ~pale), return_indices=True)
    thin_color = current[thin_coordinates[0], thin_coordinates[1]]
    use_thin = credible_distance > 10.
    color[use_thin] = thin_color[use_thin]
    credible_distance[use_thin] = thin_distance[use_thin]
    flecks = (alpha > 0) & (edge_distance <= 3.1) & pale & (credible_distance <= 12.)
    coverage = np.clip((255. - current.mean(2)) / np.maximum(255. - color.mean(2), 1.), .32, .90)
    result[:, :, :3][flecks] = np.rint(color[flecks]).astype(np.uint8)
    result[:, :, 3][flecks] = np.rint(result[:, :, 3][flecks].astype(float) * coverage[flecks]).astype(np.uint8)
    candidate |= flecks
    # Explicit follow-up: make every white/pale pixel dark, including points
    # inside the tree canopy. Preserve texture variation and color proportions
    # while capping their intensity; this is deliberately broader than unmatting.
    current = result[:, :, :3].astype(np.float64)
    global_pale = (alpha > 0) & white_or_pale(current) if darken_pale else np.zeros(alpha.shape, dtype=bool)
    brightness = current.mean(2)
    dark_brightness = np.clip(72. + (brightness-130.)*.21, 72., 98.)
    dark = current * (dark_brightness/np.maximum(brightness, 1.))[:, :, None]
    dark *= np.minimum(1.,120./np.maximum(dark.max(2),1.))[:, :, None]
    result[:, :, :3][global_pale] = np.rint(dark[global_pale]).astype(np.uint8)
    candidate |= global_pale
    padding_distance, padding_coordinates = ndi.distance_transform_edt(alpha == 0, return_indices=True)
    padding = (alpha == 0) & (padding_distance <= 4.)
    nearest_rgb = result[padding_coordinates[0], padding_coordinates[1], :3]
    result[:, :, :3][padding] = nearest_rgb[padding]
    changed = np.any(result != cell, axis=2)
    candidate &= changed
    padding &= changed
    final_rgb = result[:, :, :3].astype(np.float64)
    boundary = (alpha > 0) & (edge_distance <= 3.1)
    before_pale = boundary & (rgb.mean(2) > 130.) & ((rgb.max(2)-rgb.min(2)) < 65.)
    after_pale = boundary & (final_rgb.mean(2) > 130.) & ((final_rgb.max(2)-final_rgb.min(2)) < 65.)
    return result, candidate, padding, {
        'boundary_before': int(before_pale.sum()), 'boundary_after': int(after_pale.sum()),
        'edge_flecks_replaced': int(flecks.sum()),
        'global_pale_before': int(((alpha > 0) & white_or_pale(rgb)).sum()),
        'global_pale_after': int(((alpha > 0) & white_or_pale(final_rgb)).sum()),
        'global_pixels_darkened': int(global_pale.sum())}


def tile(image, bounds, color, scale=1):
    crop = image.crop(bounds)
    canvas = Image.new('RGBA', crop.size, color + (255,))
    canvas.alpha_composite(crop)
    return canvas.convert('RGB').resize((crop.width * scale, crop.height * scale), Image.Resampling.NEAREST)


def main():
    source = ART / 'Nature.png'
    before = Image.open(source).convert('RGBA')
    original = np.asarray(before)
    output = original.copy()
    reports = []
    for index, name in SELECTED.items():
        x, y = index % 4 * 512, index // 4 * 512
        cleaned, mask, padding, pale_metrics = clean_cell(original[y:y+512, x:x+512])
        output[y:y+512, x:x+512] = cleaned
        reports.append({'index': index, 'name': name,
                        'visible_pixels_changed': int(mask.sum()),
                        'edge_pixels_changed': int((mask &
                            (ndi.distance_transform_edt(original[y:y+512, x:x+512, 3] > 0) <= 3.1)).sum()),
                        'bright_low_chroma_boundary_pixels': pale_metrics,
                        'transparent_padding_rgb_pixels_changed': int(padding.sum()),
                        'opaque_edge_pixels_changed': int((mask &
                            (original[y:y+512, x:x+512, 3] == 255) &
                            (ndi.distance_transform_edt(original[y:y+512, x:x+512, 3] > 0) <= 3.1)).sum()),
                        'interior_pixels_changed': int((mask &
                            (ndi.distance_transform_edt(original[y:y+512, x:x+512, 3] > 0) > 3.1)).sum()),
                        'alpha_coverage_before': float(original[y:y+512, x:x+512, 3].sum()/255.),
                        'alpha_coverage_after': float(cleaned[:, :, 3].sum()/255.)})
    after = Image.fromarray(output)
    destination = ART / 'Nature-Clean.png'
    after.save(destination)
    nature = next(entry for entry in json.loads((ART/'AssetMetadata.json').read_text())
                  if entry['name'] == 'Nature')
    # Asset-sized pairs on three mattes expose both halos and excess erosion.
    for index in (0, 1, 6, 10, 11, 12, 13):
        px, py, width, height = nature['regions'][index]['pixels']
        bounds = (px, py, px+width, py+height)
        sheet = Image.new('RGB', (width*2+36, (height+30)*3+14), '#263139')
        draw = ImageDraw.Draw(sheet)
        for row, color in enumerate(((12, 19, 21), (226, 221, 209), (36, 60, 82))):
            yy = 25 + row*(height+30)
            sheet.paste(tile(before, bounds, color), (12, yy))
            sheet.paste(tile(after, bounds, color), (width+24, yy))
            draw.text((12, yy-18), f'{SELECTED[index]} BEFORE', fill='white')
            draw.text((width+24, yy-18), 'AFTER', fill='white')
        sheet.save(ART/f'Nature-Edge-Review-{index:02}.jpg', quality=96)
        if index in (0, 1):
            zoom_bounds = (px+int(width*.5), py+int(height*.25), px+width, py+int(height*.75))
            zoom_width, zoom_height = zoom_bounds[2]-zoom_bounds[0], zoom_bounds[3]-zoom_bounds[1]
            zoom = Image.new('RGB', (zoom_width*8, zoom_height*4), (7, 10, 12))
            for column, image in enumerate((before, after)):
                zoom.paste(tile(image, zoom_bounds, (7, 10, 12)).resize((zoom_width*4,zoom_height*4),Image.Resampling.NEAREST), (column*zoom_width*4, 0))
            zoom.save(ART/f'Nature-Edge-Zoom-{index:02}.png')
            final_zoom = tile(after, zoom_bounds, (7, 10, 12)).resize((zoom_width*4,zoom_height*4),Image.Resampling.NEAREST)
            final_zoom.save(ART/f'Nature-Tree-Final-Zoom-{index:02}.png')
            tile(after, bounds, (7, 10, 12), 2).save(ART/f'Nature-Tree-Final-{index:02}.png')
    # Show every cell, including untouched reeds, grasses, flowers, stone, roots.
    sheet = Image.new('RGB', (2048, 2048), (15, 23, 26))
    sheet.paste(after, (0, 0), after)
    sheet.resize((1280, 1280), Image.Resampling.LANCZOS).save(ART/'Nature-Clean-Review.jpg', quality=96)
    protected = [i for i in range(16) if i not in SELECTED]
    assert all(np.array_equal(original[i//4*512:(i//4+1)*512, i%4*512:(i%4+1)*512],
        output[i//4*512:(i//4+1)*512, i%4*512:(i%4+1)*512]) for i in protected)
    assert all(r['bright_low_chroma_boundary_pixels']['global_pale_after'] == 0 for r in reports)
    assert np.array_equal(original[:, :, 3] > 0, output[:, :, 3] > 0)
    report = {'source': str(source), 'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
              'result': str(destination), 'result_sha256': hashlib.sha256(destination.read_bytes()).hexdigest(),
              'method': 'Local edge cleanup followed by the explicit user-requested global darkening of all white/pale pixels in affected foliage. RGB bleeds four pixels into transparent padding for bilinear sampling; its alpha remains zero.',
              'bright_low_chroma_metric': 'Original nonzero alpha boundary within 3.1 pixels of zero alpha, RGB mean > 130, max(RGB)-min(RGB) < 65.',
              'global_white_or_pale_metric': 'Every nonzero alpha pixel with (RGB mean > 130 and max-min < 90) OR (min > 110 and max > 160). Darkened to mean 72..98, maximum channel <= 120.',
              'cells': reports, 'untouched_cells': protected,
              'pixels_changed': int(np.any(original != output, axis=2).sum()),
              'silhouette_pixels_added_or_removed': 0,
              'interior_pixels_intentionally_darkened': sum(r['interior_pixels_changed'] for r in reports)}
    (ART/'Nature-Edge-Cleanup.json').write_text(json.dumps(report, indent=2))
    (ART/'Nature-Cleanup-README.md').write_text('''# Foliage correction, revision 02

The user's latest instruction is to darken or remove **any white pixels** in the
affected trees and brush. This supersedes the earlier preservation of pale
interior highlights for these seven foliage cells. The final pass darkens white,
pale cream and bright neutral paint across the whole affected sprite, not only
the border. It retains color ratios and local brightness variation, with no
alpha pixels removed. Darkening intentionally includes pale interior paint.

Only cells 0, 1, 6, 10, 11, 12 and 13 change. The other nine cells, including
grasses, reeds, flowers and separate stone assets, remain byte-identical. Original
atlas dimensions, UVs and anchors are unchanged. Four pixels of color padding
retain zero alpha and prevent filtering from reintroducing a matte fringe.

`Nature-Clean.png` is the final atlas. `Nature-Tree-Final-00.png` and `01.png` show
only the corrected trees; `Nature-Tree-Final-Zoom-00.png` and `01.png` are 4x
nearest-neighbor detail crops. The JSON report records the exact thresholds,
changed cells, remaining pale pixels and hashes. Earlier comparison images are
development evidence, not the final artwork.
''', encoding='utf-8')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
