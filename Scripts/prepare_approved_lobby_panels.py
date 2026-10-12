from pathlib import Path
import json, hashlib
from PIL import Image
ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource/LobbyRestart/ApprovedConcept'
record = json.loads((ART/'Generated-Panel-Prompts.json').read_text(encoding='utf-8'))
rows = []
entries = record['assets'] + [json.loads((ART/(name+'-Generation-Record.json')).read_text(encoding='utf-8')) for name in ('Cavern','Drape','Library','MerchantFacade')]
for entry in entries:
    source = ART/entry['source']
    image = Image.open(source).convert('RGBA')
    target = ART/(entry['name']+'Native.png')
    image.resize(tuple(entry['native']), Image.Resampling.NEAREST).save(target)
    rows.append(dict(name=entry['name'], source=source.name,
        source_dimensions=list(image.size), source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
        production=target.name, native_dimensions=entry['native'],
        production_sha256=hashlib.sha256(target.read_bytes()).hexdigest(),
        asset='/Game/Art/LobbyRestart/ApprovedConcept/T_Approved'+entry['name'],
        content_edits=False, sampler='nearest', intended_surface='real world-axis vertical ornament plane'))
(ART/'Generated-Panel-Manifest.json').write_text(json.dumps(dict(mode=record['mode'],textures=rows),indent=2)+'\n',encoding='utf-8')
print(json.dumps(rows,indent=2))
