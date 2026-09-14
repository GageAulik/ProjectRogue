"""User-authorized removal of a generated checkerboard; preserve the source.

The painted masonry is warm chromatic stone and the fake background is bright
neutral gray. Only bright-neutral components connected to the image border
or explicitly sampled open-air points are removed; interior stone stays solid.
"""
from pathlib import Path
import sys, json, hashlib, shutil
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / '.tools/art'))
import numpy as np
from PIL import Image
from scipy import ndimage as ndi

root = Path(__file__).resolve().parents[1]
folder = root / 'ArtSource/ArtPreview'
source = folder / 'ObliqueArch-Parallel-Generated.png'
if not source.exists():
    shutil.copy2(folder / 'ObliqueArch.png', source)
im = Image.open(source).convert('RGB')
rgb = np.array(im).astype(np.int16)
neutral = (rgb.max(2)-rgb.min(2) <= 12) & (rgb.min(2) >= 171)
labels, n = ndi.label(neutral)
border = np.unique(np.r_[labels[0],labels[-1],labels[:,0],labels[:,-1]])
selected = set(int(i) for i in border if i)
# Open passage and small air pockets between leaves, all visually checked.
for x,y in [(600,650),(1112,510),(1151,480),(1137,816)]:
    if labels[y,x]: selected.add(int(labels[y,x]))
background = np.isin(labels, list(selected))
# Air gaps enclosed by the ivy on the unlit right silhouette were inspected
# against a dark matte; this bounded strip excludes the bright masonry faces.
yy, xx = np.indices(background.shape)
background |= neutral & (xx > 1105) & (yy > 450) & (yy < 880)
background |= neutral & (xx > 1010) & (yy > 660) & (yy < 945)
# Very small isolated matte specks outside the structure cannot be real art.
foreground = ~background
components, count = ndi.label(foreground)
sizes = np.bincount(components.ravel())
foreground &= sizes[components] >= 14
# One-pixel soft edge keeps the cutout smooth when minified. No blur of paint.
inside = ndi.distance_transform_edt(foreground)
alpha = np.clip((inside-.45)*255,0,255).astype('uint8')
out = Image.fromarray(rgb.astype('uint8')).convert('RGBA')
out.putalpha(Image.fromarray(alpha))
out.save(folder/'ObliqueArch.png')
preview = Image.new('RGBA',im.size,(18,28,29,255)); preview.alpha_composite(out)
preview.convert('RGB').save(folder/'ObliqueArch-MatteReview.jpg',quality=95)
report = dict(source=source.name, source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
    result='ObliqueArch.png',result_sha256=hashlib.sha256((folder/'ObliqueArch.png').read_bytes()).hexdigest(),
    size=list(im.size),alpha_bounds=out.getbbox(),transparent_pixels=int((alpha==0).sum()),
    method='Connected bright-neutral background mask, 0.45px alpha edge; original RGB paint retained',
    pillar_foot_centers=[[353,750],[904,1111]],pillar_lowest_front_contacts=[[377,878],[944,1245]])
(folder/'ObliqueArchMetadata.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
