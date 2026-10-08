"""Measure the native renderer comparisons without altering their pixels.

The square-cell test excludes the top and bottom HUD bands. Remaining small
world labels can reduce the fraction, so this supports (never replaces) visual
review. Run on a completed capture folder containing Report.json.
"""
from pathlib import Path
import argparse
import json
import math

import numpy as np
from PIL import Image


def grid_measure(path, cell):
    pixels = np.asarray(Image.open(path).convert('RGB'))
    height, width = pixels.shape[:2]
    # This matches the centered ScreenPosition/ViewportPixels shader's complete
    # cells. Partial viewport-edge cells are deliberately excluded.
    x_offset = (width / 2) % cell
    y_offset = (height / 2) % cell
    x0 = math.ceil((max(80, width * .04) - x_offset) / cell) * cell + x_offset
    y0 = math.ceil((max(150, height * .12) - y_offset) / cell) * cell + y_offset
    x1 = math.floor((width - max(80, width * .04) - x_offset) / cell) * cell + x_offset
    y1 = math.floor((height - max(180, height * .15) - y_offset) / cell) * cell + y_offset
    if any(abs(value-round(value)) > 1.e-8 for value in (x0,y0,x1,y1)):
        # Half-pixel boundaries for odd resolutions are measured by the C++
        # sampling test; the shipped review resolutions all have even bounds.
        return {'available': False, 'reason': 'non-integral ROI boundary', 'cell_pixels': cell}
    x0,y0,x1,y1 = map(round,(x0,y0,x1,y1))
    roi = pixels[y0:y1,x0:x1]
    blocks = roi.reshape((y1-y0)//cell,cell,(x1-x0)//cell,cell,3).transpose(0,2,1,3,4)
    equal = np.all(blocks == blocks[:,:,0:1,0:1,:], axis=(2,3,4))
    return {'available': True, 'cell_pixels': cell, 'roi': [x0,y0,x1,y1],
            'complete_cells': int(equal.size), 'exactly_uniform_cells': int(equal.sum()),
            'uniform_fraction': float(equal.mean())}


parser = argparse.ArgumentParser()
parser.add_argument('capture', type=Path)
args = parser.parse_args()
report_path = args.capture / 'Report.json'
report = json.loads(report_path.read_text(encoding='utf-8-sig')) if report_path.exists() else None
with Image.open(args.capture / 'Comparisons' / 'Court-Untreated.png') as first:
    width = first.width
if report and width != report['width']:
    raise SystemExit('Comparison PNG width disagrees with the audit report')
records = []
for view in ('Court','Campfire','Mirror','Pool'):
    for treatment,columns in (('Untreated',640),('Subtle',640),('Coarse',384)):
        cell = max(1,math.floor(width / columns + .5))
        path = args.capture / 'Comparisons' / f'{view}-{treatment}.png'
        if not path.exists():
            raise SystemExit(f'Missing comparison: {path}')
        result = grid_measure(path,cell)
        result.update(view=view,treatment=treatment,path=str(path))
        records.append(result)

summary = {'records': records, 'audit_report_present': report is not None,
           'method': 'RGB equality within complete centered output cells; excludes top/bottom HUD bands',
           'scope': 'Rendered block-grid evidence only; no inference of aesthetic acceptance, UI clarity or performance',
           'rendered_grid_present': all(record.get('available') and record['uniform_fraction'] >= .97
                                        for record in records if record['treatment'] != 'Untreated')}
out = args.capture / 'PixelGridMeasurements.json'
out.write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8')
print(json.dumps(summary,indent=2))
