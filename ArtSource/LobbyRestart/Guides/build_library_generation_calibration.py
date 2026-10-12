"""Empirical generation calibration; this is NOT the approved game camera.

The renderer repeatedly flattens the long shelves. This exaggerated input is
only a generation aid. Acceptance still compares its painted output against the
actual 37.45372-degree game projection; no production source image is edited.
"""
from pathlib import Path
import importlib.util
import math
import json
import numpy as np

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('baseline_geometry', here/'build_geometry_guides.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
angle = 40.7
sine = math.tan(math.radians(angle))
g.SIN50 = sine
g.COS50 = math.sqrt(1-sine*sine)
g.DOWN = np.array([-sine*g.SQRT_HALF, sine*g.SQRT_HALF, -g.COS50])
g.TOWARD_CAMERA = np.cross(g.RIGHT, g.DOWN)
g.GROUND_ANGLE = angle
g.OUT = here/'Library-GenerationCalibration'
g.OUT.mkdir(exist_ok=True)
record = g.rasterize(g.library())
record.update(role='empirical_generation_compensation_not_approved_camera',
              input_ground_angle=angle, acceptance_ground_angle=37.45371956,
              reason='Previous renderer flattened long shelf edges to34.25degrees from37.45degree input; generated output must still be traced.')
(g.OUT/'Calibration.json').write_text(json.dumps(record,indent=2)+'\n',encoding='utf-8')
print(json.dumps(record))
