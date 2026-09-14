from pathlib import Path
from PIL import Image,ImageDraw
import numpy as np
root=Path(__file__).resolve().parents[1]/'ArtSource/ArtPreview'
im=Image.open(root/'SpiritWings-Generated.png').convert('RGB')
a=np.asarray(im)
p=[(216,193),(506,188),(774,194),(1032,192),(1287,201),(1556,204),(1843,190),(2113,193),
   (217,523),(506,525),(768,526),(1027,526),(1288,535),(1555,546),(1843,531),(2100,531)]
out=Image.new('RGB',(1024,256),(20,20,20));d=ImageDraw.Draw(out);eyes=[]
for i,(x,y) in enumerate(p):
    crop=a[y-5:y+6,x-5:x+6].astype(float)
    score=crop[:,:,1]-abs(crop[:,:,0]-crop[:,:,2])*.2
    yy,xx=np.unravel_index(score.argmax(),score.shape)
    eyes.append((x-5+int(xx),y-5+int(yy)))
    out.paste(im.crop((x-25,y-25,x+25,y+25)).resize((100,100)),((i%8)*128,(i//8)*128))
    d.text(((i%8)*128,(i//8)*128+102),str(i)+' '+str(eyes[-1]),fill='white')
print(eyes)
out.save(root/'SpiritWings-QA-Heads.png')
