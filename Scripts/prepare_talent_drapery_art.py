"""Prepare the revised talent backdrop on its existing 480-by-300 native grid.

The image edit is authored with the built-in image_gen tool. This script only
creates the deterministic nearest-sampled production derivative; original source
art and its complete generation prompt remain unchanged.
"""
from pathlib import Path
import hashlib
import json
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource/AscensionMenus'
SOURCE = ART / 'UnifiedTree-AdultDrapery-Source.png'
OUTPUT = ART / 'AscensionTreeSceneAdultDrapery.png'
MANIFEST = ART / 'AdultDraperyImportManifest.json'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    originals = [ART / 'UnifiedTree-Source.png', ART / 'AscensionTreeScene.png', SOURCE]
    before = {path.name: digest(path) for path in originals}
    image = Image.open(SOURCE).convert('RGB')
    # Follow the established backdrop's aspect normalization and native budget.
    # The original generated canvas is retained verbatim beside this derivative.
    native = image.resize((480, 300), Image.Resampling.NEAREST)
    native.resize((1440, 900), Image.Resampling.NEAREST).save(OUTPUT)
    manifest = dict(
        provenance=dict(tool='built-in image_gen',
                        prompt='ArtSource/AscensionMenus/UnifiedTree-AdultDrapery-Prompt.txt',
                        edit_target='ArtSource/AscensionMenus/UnifiedTree-Source.png',
                        original_hashes=before,
                        generated_source_size=list(image.size)),
        textures=[dict(name='AscensionTreeSceneAdultDrapery',
                       source='ArtSource/AscensionMenus/AscensionTreeSceneAdultDrapery.png',
                       asset='/Game/Art/AscensionMenus/T_AscensionTreeSceneAdultDrapery',
                       native_size=[480, 300], presentation_size=[1440, 900],
                       source_sha256=digest(OUTPUT))])
    assert before == {path.name: digest(path) for path in originals}
    MANIFEST.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(manifest=str(MANIFEST), output=str(OUTPUT), originals_unchanged=True)))


if __name__ == '__main__':
    main()
