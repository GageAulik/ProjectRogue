"""Stage exact source bytes and reviewed rendering metadata; never repaint originals."""
from pathlib import Path
import hashlib, json, shutil

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'ArtSource/LobbyRestart/ArcadeSanctuary-20261009'
SURFACES=ART/'Surfaces'
SURFACES.mkdir(exist_ok=True)
OLD=ROOT/'ArtSource/LobbyRestart/ApprovedConcept'
for name in ('Native-Art-Manifest.json','Merchant-Surface-Manifest.json','Generated-Panel-Manifest.json'):
    data=json.loads((OLD/name).read_text(encoding='utf-8'))
    for row in data['textures']:
        source=OLD/row['production']
        if row['name']=='Cavern':
            source=ART/'Cavern/Cavern-Generated02.png'
            row['native_dimensions']=[1672,941]
            row['source']='ArtSource/LobbyRestart/ArcadeSanctuary-20261009/Cavern/Cavern-Generated02.png'
        shutil.copy2(source,SURFACES/row['production'])
        row['production_sha256']=hashlib.sha256(source.read_bytes()).hexdigest()
    (SURFACES/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')

calibration=json.loads((ART/'Sprite-Calibration.json').read_text(encoding='utf-8'))
rows=[]
for art in calibration['assets']:
    source=Path(art['source'])
    if not source.is_absolute(): source=ROOT/source
    relative=source.relative_to(ART) if source.is_relative_to(ART) else Path(art['family'])/source.name
    target=ART/relative
    if source!=target:
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(source,target)
    rows.append(dict(name=art['family'],file=relative.as_posix(),
        sha256=hashlib.sha256(target.read_bytes()).hexdigest(),
        asset='/Game/Art/LobbyRestart/DimensionalPass/T_DimensionalNative'+art['family'],
        source_dimensions=art['source_dimensions'],logical_canvas=art['logical_canvas'],
        ground_pivot_uv=art['pivot_uv'],projection_uv=art['inverse_uv']))
manifest=dict(revision='Art02',reviewed_for_integration=True,
    scope='Source appearance inspected; engine visual acceptance and measured screen traces remain pending.',
    textures=rows,source_pixels_modified=False,
    pixel_sampling='Per-asset logical 3-WU grid sampled before inverse perspective UV calibration.')
(ART/'Art-Manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
print(json.dumps(dict(textures=len(rows),manifest=str(ART/'Art-Manifest.json')),indent=2))
