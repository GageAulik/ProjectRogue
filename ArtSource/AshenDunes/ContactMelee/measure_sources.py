"""Read original alpha and write integration metadata; never edit image pixels."""
from pathlib import Path
from PIL import Image
import hashlib, json

root=Path(__file__).resolve().parent
sheets=[]
for name in ['Spirit','Archer','Oracle']:
    im=Image.open(root/(name+'.png')).convert('RGBA')
    alpha=im.getchannel('A'); width,height=im.size
    mask=alpha.point(lambda a:255 if a>=140 else 0)
    columns=[mask.crop((x,0,x+1,height)).getbbox() is not None for x in range(width)]
    groups=[];start=None
    for x,occupied in enumerate(columns+[False]):
        if occupied and start is None:start=x
        if not occupied and start is not None:
            if x-start>10:groups.append([start,x])
            start=None
    assert len(groups)==4,(name,groups)
    bounds=[]
    for left,right in groups:
        own=mask.crop((left,0,right,height)).getbbox()
        bounds.append([left+own[0],own[1],left+own[2],own[3]])
    canvas_w=max(b[2]-b[0] for b in bounds)+6
    canvas_h=max(b[3]-b[1] for b in bounds)+6
    frames=[]
    for index,b in enumerate(bounds):
        low=mask.crop((b[0],b[3]-max(12,round((b[3]-b[1])*.12)),b[2],b[3]))
        # The lowest robe/feet establish the physical ground pivot, excluding
        # the projecting hands, weapon and hovering crystal ornaments.
        low_bounds=low.getbbox()
        pivot_x=b[0]+(low_bounds[0]+low_bounds[2])*.5
        pivot_y=b[3]-2
        x=round(pivot_x-canvas_w*.5)
        x=max(b[2]+3-canvas_w,min(x,b[0]-3))
        x=max(0,min(x,width-canvas_w))
        y=max(0,min(b[1]-3,height-canvas_h))
        # A fixed canvas can include a neighbor; the material clips to this
        # measured pose-only box at the same alpha threshold, without editing
        # or resampling the original transparent source.
        clip=[b[0]-x,b[1]-y,b[2]-b[0],b[3]-b[1]]
        assert x<=b[0] and x+canvas_w>=b[2] and y<=b[1] and y+canvas_h>=b[3]
        foreign=sum(1 for ox in range(x,x+canvas_w) for oy in range(y,y+canvas_h)
                    if mask.getpixel((ox,oy)) and not(b[0]<=ox<b[2] and b[1]<=oy<b[3]))
        frames.append({'index':index,'rect':[x,y,canvas_w,canvas_h],
                       'pivot':[pivot_x-x,pivot_y-y],'sourcePivot':[pivot_x,pivot_y],
                       'alphaBounds':b,'clipRect':clip,
                       'foreignAlphaPixelsBeforeClip':foreign,'foreignAlphaPixelsAfterClip':0})
    sheet={'name':name,'file':name+'.png','width':width,'height':height,'columns':4,'rows':1,
           'budget':48,'nativeFacing':1,'canvas':[canvas_w,canvas_h],
           'standingFraction':round((bounds[0][3]-bounds[0][1])/canvas_h,6),
           'sha256':hashlib.sha256((root/(name+'.png')).read_bytes()).hexdigest(),'frames':frames}
    sheets.append(sheet)
    print(json.dumps({'name':name,'size':im.size,'canvas':sheet['canvas'],'bounds':bounds,'pivots':[f['sourcePivot'] for f in frames],'foreign': [f['foreignAlphaPixelsBeforeClip'] for f in frames]}))
(root/'Measurements.json').write_text(json.dumps({'schema':1,'alphaThreshold':140,
    'sourcePolicy':'Unchanged built-in image-generation PNGs. Measurement script reads alpha only. Fixed canvas per sheet; material clipRect excludes neighboring poses. Runtime nearest coarse sampling caps ordinary sprite canvas at48 pixels.',
    'sheets':sheets},indent=2)+'\n',encoding='utf-8')
