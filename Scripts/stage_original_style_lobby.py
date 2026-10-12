"""Stage a revision manifest without altering any raster pixels."""
from pathlib import Path
import argparse
import hashlib
import json
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource/LobbyRestart/OriginalStyle-20261010'
parser = argparse.ArgumentParser()
parser.add_argument('--revision', required=True)
parser.add_argument('--with-props', action='store_true')
args = parser.parse_args()
entries = [
    ('Stone','Surfaces/Stone-Generated01.png','/Game/Art/LobbyRestart/OriginalStyle/T_OriginalStyleStone',True),
    ('Cavern','Surfaces/Cavern-Generated01.png','/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedCavern',False)]
sources = [
    'C:/Users/Gage/.codex/generated_images/01a11dc3-e5b0-7052-9502-2c4adff6c583/exec-2e63518e-d84d-41e2-a23e-6b01b8c92f0e.png',
    'C:/Users/Gage/.codex/generated_images/01a11dc3-e5b0-7052-9502-2c4adff6c583/exec-a9d08e5c-a8de-48c4-b716-49b6a6d3db2d.png']
rows, records = [], []
for i,(name,file,asset,wrap) in enumerate(entries):
    p=ART/file
    sha=hashlib.sha256(p.read_bytes()).hexdigest()
    rows.append(dict(name=name,file=file,asset=asset,wrap=wrap,sha256=sha,source_dimensions=Image.open(p).size))
    records.append(dict(name=name,source=sources[i],file=file,sha256=sha,tool='built-in image_gen',source_pixels_modified=False))
if args.with_props:
    calibration=json.loads((ART/'Sprite-Calibration.json').read_text(encoding='utf-8'))
    expected={'Monument':8,'Portal':0,'Canopy':7,'Equipment':2,'Merchant':4,'Library':6,'Chest':1}
    assert len(calibration['assets'])==7
    assert {entry['family']:entry['station'] for entry in calibration['assets']}==expected
    measurements=json.loads((ART/'Source-Measurements.json').read_text(encoding='utf-8'))
    measured={entry['family']:entry for entry in measurements['assets']}
    for entry in calibration['assets']:
        source=Path(entry['source'])
        if not source.is_absolute():
            source=ROOT/source
        assert hashlib.sha256(source.read_bytes()).hexdigest()==measured[entry['family']]['expected_sha256']
        rows.append(dict(name=entry['family'],file=source.relative_to(ART).as_posix(),
            asset='/Game/Art/LobbyRestart/DimensionalPass/T_DimensionalNative'+entry['family'],
            sha256=hashlib.sha256(source.read_bytes()).hexdigest(),source_dimensions=Image.open(source).size,
            projection_uv=entry['inverse_uv'], logical_canvas=entry['logical_canvas'], ground_pivot_uv=entry['pivot_uv']))
data=dict(revision=args.revision,reviewed_for_integration=True,floor_exposure=.70,stone_exposure=1,textures=rows)
(ART/'Manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
(ART/'Surfaces/Generation-Records.json').write_text(json.dumps(records,indent=2)+'\n',encoding='utf-8')
print(json.dumps(dict(revision=args.revision,textures=len(rows)),indent=2))
