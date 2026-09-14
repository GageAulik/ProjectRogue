"""Read-only alpha evidence for the imported four-character portrait sheet."""
from pathlib import Path
import ast
import hashlib
import json
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1]
source = root / 'ArtSource/Pan/CombatPortraits.png'
original = hashlib.sha256(source.read_bytes()).hexdigest()
image = Image.open(source)
assert image.mode == 'RGBA' and image.size == (1254, 1254)
alpha = np.asarray(image)[:, :, 3]
assert alpha.min() == 0
parsed = ast.parse((root / 'Scripts/analyze_animation_layouts.py').read_text())
function = next(n for n in parsed.body if isinstance(n, ast.FunctionDef) and n.name == 'components')
exec(compile(ast.Module(body=[function], type_ignores=[]), 'alpha_components', 'exec'))
parts = components(alpha > 10)
assert len(parts) == 4
parts.sort(key=lambda b: int((b[1]+b[3])/2/(image.height/2))*2+int((b[0]+b[2])/2/(image.width/2)))
characters = ('FallenHoplite', 'Hecate', 'Atalanta', 'StyxWolf')
regions = ((51,10,577,631), (663,97,1250,632), (39,656,599,1237), (609,660,1230,1227))
frames = []
for character, part, rect in zip(characters, parts, regions):
    x0,y0,x1,y1 = rect
    assert x0 <= part[0] and y0 <= part[1] and x1 >= part[2] and y1 >= part[3]
    for other in parts:
        if other is part: continue
        for index in range(0, len(other[5]), 4):
            left,y = other[5][index]; right,_ = other[5][index+1]
            assert not (y0 <= y < y1 and right > x0 and left < x1), character + ' contains neighboring portrait'
    frames.append(dict(character=character, alpha_bounds=part[:4], render_region=rect,
                       pose_pixels=part[4], complete_silhouette=True, neighboring_pose_pixels=0))
assert hashlib.sha256(source.read_bytes()).hexdigest() == original
report = dict(source=str(source), sha256=original, size=image.size,
              transparent_pixels=int((alpha == 0).sum()), frames=frames,
              raster_processing='None; original RGBA source and alpha retained')
(root / 'ArtSource/Pan/PortraitMeasurements.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('Four complete, isolated, genuinely transparent portraits verified.')
