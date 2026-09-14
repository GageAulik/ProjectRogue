"""Download selected CC0 SFX and retain source-page evidence. No remote code is run."""
from pathlib import Path
from urllib.request import Request, urlopen
from urllib.parse import urljoin
import re, json, hashlib, zipfile
from datetime import datetime, timezone

ROOT = Path(__file__).resolve().parents[1] / 'AudioSource/Combat'
SOURCES = [
 ('Battle', 'artisticdude (Ogrebane)', 'https://opengameart.org/content/battle-sound-effects', []),
 ('Minotaur', 'Brandon Morris (HaelDB)', 'https://opengameart.org/content/osare-minotaur-sounds', []),
 ('KenneyRPG', 'Kenney', 'https://kenney.nl/assets/rpg-audio',
  ['https://kenney.nl/media/pages/assets/rpg-audio/8e99002d76-1677590336/kenney_rpg-audio.zip']),
 ('KenneyImpact', 'Kenney', 'https://kenney.nl/assets/impact-sounds',
  ['https://kenney.nl/media/pages/assets/impact-sounds/87b4ddecda-1677589768/kenney_impact-sounds.zip']),
 ('StarNinjasSword', 'StarNinjas', 'https://opengameart.org/node/122900',
  ['https://opengameart.org/sites/default/files/sword_-_starninjas_1.zip',
   'https://opengameart.org/sites/default/files/sword_clash_-_starninjas_0.zip']),
 ('WolfMonster', 'CaveboyTup', 'https://opengameart.org/content/wolf-monster-sound',
  ['https://opengameart.org/sites/default/files/wolf_monster_6.mp3']),
 ('EarthElement', 'qubodup', 'https://opengameart.org/content/earth-element-magic-spell',
  ['https://opengameart.org/sites/default/files/Earth%20Element%20Magic%20Spell_3.ogg']),
 ('MagicSpell', 'JaggedStone', 'https://opengameart.org/content/magic-spell-sfx', []),
]

def fetch(url):
    with urlopen(Request(url, headers={'User-Agent':'Mozilla/5.0 (asset acquisition)'}), timeout=45) as r:
        return r.read()

def main():
    records=[]
    for name, author, page, links in SOURCES:
        evidence = ROOT/'Licenses'/f'{name}.html'
        evidence.parent.mkdir(parents=True, exist_ok=True)
        html=fetch(page)
        evidence.write_bytes(html)
        assert b'CC0' in html or b'zero/1.0' in html, f'License not found: {name}'
        if not links:
            links = list(dict.fromkeys(urljoin(page, m) for m in re.findall(r'href="([^"]+\.(?:ogg|zip|wav|mp3))"', html.decode()) if '/sites/default/files/' in m))
        files=[]
        for url in links:
            target=ROOT/'Originals'/name/url.rsplit('/',1)[1].replace('%20',' ')
            target.parent.mkdir(parents=True,exist_ok=True)
            if not target.exists(): target.write_bytes(fetch(url))
            if target.suffix=='.zip':
                with zipfile.ZipFile(target) as z:
                    base=(target.parent/target.stem).resolve()
                    for info in z.infolist():
                        dest=(base/info.filename).resolve()
                        assert dest.is_relative_to(base), 'Archive path escape'
                        if not info.is_dir() and dest.suffix.lower() in ('.wav','.ogg','.mp3','.txt'):
                            dest.parent.mkdir(parents=True,exist_ok=True)
                            dest.write_bytes(z.read(info))
            files.append({'url':url,'file':str(target.relative_to(ROOT)), 'sha256':hashlib.sha256(target.read_bytes()).hexdigest()})
        records.append({'id':name,'author':author,'source':page,'license':'CC0-1.0','license_url':'https://creativecommons.org/publicdomain/zero/1.0/','files':files})
        print(name, len(files), 'downloads', flush=True)
    (ROOT/'sources.json').write_text(json.dumps({'acquired_utc':datetime.now(timezone.utc).isoformat(),'sources':records},indent=2),encoding='utf-8')
    (ROOT/'Licenses/CC0-1.0.html').write_bytes(fetch('https://creativecommons.org/publicdomain/zero/1.0/legalcode.en'))

if __name__=='__main__': main()
