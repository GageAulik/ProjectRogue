"""Pack original generated menu artwork using the approved sprite-cleanup workflow.

Preserves source files and real alpha. The small native canvases establish the
same deliberate apparent pixel scale as the rest of the production interface.
"""
from pathlib import Path
import hashlib
import json
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'ArtSource/AscensionMenus'
RECORDS = []


def save_sprite(source, rect, name, native, trim=False):
    image = Image.open(ART / source).convert('RGBA').crop(rect)
    if trim:
        # Ignore only near-invisible outer glow when choosing the sprite's box.
        box = image.getchannel('A').point(lambda value: 255 if value > 24 else 0).getbbox()
        if box:
            image = image.crop(box)
    size = native
    ratio = min((size[0] - 4) / image.width, (size[1] - 4) / image.height)
    scaled = image.resize((max(1, round(image.width * ratio)), max(1, round(image.height * ratio))), Image.Resampling.NEAREST)
    canvas = Image.new('RGBA', size)
    canvas.alpha_composite(scaled, ((size[0]-scaled.width)//2, (size[1]-scaled.height)//2))
    # Fully transparent RGB is black to avoid bright matte leaks in fallback paths.
    pixels = list(canvas.getdata())
    canvas.putdata([(r,g,b,a) if a > 8 else (0,0,0,0) for r,g,b,a in pixels])
    output = ART / (name + '.png')
    canvas.resize((size[0]*4,size[1]*4), Image.Resampling.NEAREST).save(output)
    RECORDS.append(dict(name=name,source=str(output.relative_to(ROOT)).replace('\\','/'),
        asset='/Game/Art/AscensionMenus/T_'+name,native_size=size,
        source_sha256=hashlib.sha256(output.read_bytes()).hexdigest()))
    return canvas


goddesses = [
    save_sprite('Goddesses-Source.png',(0,0,768,1024),'AscensionGoddessLeft',(104,208),True),
    save_sprite('Goddesses-Source.png',(768,0,1536,1024),'AscensionGoddessRight',(104,208),True),
]
emblem_names=['MenuShrine','MenuOptions','MenuReroll','MenuBanish','MenuLock','MenuCrest']
emblems=[]
for index,name in enumerate(emblem_names):
    x,y=index%3*512,index//3*512
    emblems.append(save_sprite('MenuEmblems-Source.png',(x,y,x+512,y+512),name,(64,64),True))
if (ART/'UnifiedTree-Source.png').exists():
    source=Image.open(ART/'UnifiedTree-Source.png').convert('RGB')
    native=source.resize((480,300),Image.Resampling.NEAREST)
    output=ART/'AscensionTreeScene.png'
    native.resize((1440,900),Image.Resampling.NEAREST).save(output)
    RECORDS.append(dict(name='AscensionTreeScene',source=str(output.relative_to(ROOT)).replace('\\','/'),
        asset='/Game/Art/AscensionMenus/T_AscensionTreeScene',native_size=[480,300],
        source_sha256=hashlib.sha256(output.read_bytes()).hexdigest()))
(ART/'ImportManifest.json').write_text(json.dumps(dict(textures=RECORDS),indent=2),encoding='utf-8')
preview=Image.new('RGBA',(1000,600),(15,20,24,255))
for image,x in zip(goddesses,(10,760)):
    preview.alpha_composite(image.resize((208,416),Image.Resampling.NEAREST),(x,92))
for index,image in enumerate(emblems):
    x=270+index%3*158;y=120+index//3*180
    preview.alpha_composite(image.resize((128,128),Image.Resampling.NEAREST),(x,y))
preview.convert('RGB').save(ART/'Production-Preview.png')
print(json.dumps(dict(textures=len(RECORDS),manifest=str(ART/'ImportManifest.json'))))
