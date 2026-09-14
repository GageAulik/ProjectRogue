"""Prepare original generated sprites: measured crops, hard alpha, native pixels.

The user authorized Python background/edge cleanup in this art revision.
Never overwrite the preserved image-generation sources.
"""
from pathlib import Path
import json, shutil, hashlib
from PIL import Image, ImageDraw

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'ArtSource/CombatWaves'
GEN=Path('C:/Users/Gage/.codex/generated_images/01a08d71-818d-7942-a493-1ec4cfa72490')
SOURCES={
 'ShieldSkeletonBody':'exec-f830be28-e1a8-4e85-be59-debe62e79afd.png',
 'ShieldSkeletonShield':'exec-b0de5b83-92da-4f7b-923f-a9b154742889.png',
 'WhirlBat':'exec-71b673db-1afe-42ab-b74a-2f641ab31d73.png',
 'ObolCoin':'exec-0d3acf02-868d-48a8-9a4e-d52c845ca066.png',
}
ART.mkdir(parents=True,exist_ok=True)
manifest=[]
for name,filename in SOURCES.items():
    raw=ART/(name+'-Source.png')
    if not raw.exists():shutil.copy2(GEN/filename,raw)
    source=Image.open(raw).convert('RGBA');w,h=source.size
    grid=(3,1) if name=='ShieldSkeletonShield' else (4,2) if name=='ObolCoin' else (4,3)
    columns,rows=grid
    # Equal cells plus measured row-specific boundaries isolate the extended sword.
    rects=[]
    for row in range(rows):
        cuts=[round(i*w/columns) for i in range(columns+1)]
        if name=='ShieldSkeletonBody' and row==1:cuts=[0,round(w*.27),round(w*.52),round(w*.775),w]
        for col in range(columns):rects.append((cuts[col],round(row*h/rows),cuts[col+1],round((row+1)*h/rows)))
    if name=='WhirlBat':
        rects=[(a,y0,b,y1) for y0,y1,cuts in [(0,410,[0,355,705,1123,w]),(430,687,[0,370,738,1035,w]),(687,h,[0,370,738,1100,w])] for a,b in zip(cuts,cuts[1:])]
    poses=[]
    for rect in rects:
        pose=source.crop(rect)
        alpha=pose.getchannel('A').point(lambda a:255 if a>=128 else 0)
        pose.putalpha(alpha)
        box=alpha.getbbox()
        assert box,(name,rect)
        poses.append((pose.crop(box),box,rect))
    cell=64 if name!='ObolCoin' else 24
    sheet=Image.new('RGBA',(columns*cell,rows*cell))
    frames=[]
    for index,(pose,box,rect) in enumerate(poses):
        # Stable scale for all poses preserves character size through attack/death.
        if name=='ShieldSkeletonBody':scale=44/((poses[0][0].height+poses[1][0].height)/2)
        elif name=='WhirlBat':scale=46/max(p[0].width for p in poses)
        elif name=='ShieldSkeletonShield':scale=34/max(p[0].height for p in poses)
        else:scale=16/max(p[0].height for p in poses)
        size=(max(1,round(pose.width*scale)),max(1,round(pose.height*scale)))
        pose=pose.resize(size,Image.Resampling.NEAREST)
        # Quantized colors and binary alpha keep clean dark outlines at game scale.
        rgb=pose.convert('RGB').quantize(colors=24,method=Image.Quantize.MEDIANCUT).convert('RGB')
        rgb.putalpha(pose.getchannel('A'));pose=rgb
        if name=='ShieldSkeletonBody':
            x=(cell-size[0])//2;y=60-size[1]
            if index in (5,6):x=min(18,cell-size[0])
        elif name=='ShieldSkeletonShield':x=31;y=25
        elif name=='WhirlBat':
            eyes=[(249,277),(611,272),(985,274),(1322,276),(259,573),(640,561),(985,587),(1320,580)]
            if index<8:
                ex,ey=eyes[index]
                x=round(40-(ex-rect[0]-box[0])*scale);y=round(45-(ey-rect[1]-box[1])*scale)
            else:x=(cell-size[0])//2;y=60-size[1]
        else:x=(cell-size[0])//2;y=21-size[1]
        assert x>=0 and y>=0 and x+size[0]<=cell and y+size[1]<=cell,(name,index,size,x,y)
        # Remove isolated 1-2-pixel alpha specks without eating connected wing tips.
        pixels=pose.load();seen=set()
        for py in range(pose.height):
            for px in range(pose.width):
                if pixels[px,py][3]==0 or (px,py) in seen:continue
                todo=[(px,py)];component=[];seen.add((px,py))
                while todo:
                    cx,cy=todo.pop();component.append((cx,cy))
                    for dx,dy in [(-1,0),(1,0),(0,-1),(0,1),(-1,-1),(1,1),(-1,1),(1,-1)]:
                        nx,ny=cx+dx,cy+dy
                        if 0<=nx<pose.width and 0<=ny<pose.height and (nx,ny) not in seen and pixels[nx,ny][3]:
                            seen.add((nx,ny));todo.append((nx,ny))
                if len(component)<=2:
                    for cx,cy in component:pixels[cx,cy]=(0,0,0,0)
        sheet.alpha_composite(pose,(index%columns*cell+x,index//columns*cell+y))
        frames.append(dict(index=index,source_rect=rect,opaque_crop=box,native_rect=[x,y,x+size[0],y+size[1]]))
    output=ART/(name+'.png');sheet.save(output)
    manifest.append(dict(name=name,source=raw.name,source_size=[w,h],source_alpha_extrema=source.getchannel('A').getextrema(),
        prepared=output.name,size=list(sheet.size),cell=cell,grid=grid,frames=frames,sha256=hashlib.sha256(output.read_bytes()).hexdigest()))
    preview=Image.new('RGBA',sheet.size,(16,27,29,255));preview.alpha_composite(sheet)
    preview.resize((sheet.width*4,sheet.height*4),Image.Resampling.NEAREST).convert('RGB').save(ART/(name+'-Preview.png'))
body=Image.open(ART/'ShieldSkeletonBody.png').crop((0,0,64,64))
shields=Image.open(ART/'ShieldSkeletonShield.png')
preview=Image.new('RGBA',(64*4,64),(16,27,29,255))
for i in range(4):
    preview.alpha_composite(body,(i*64,0))
    if i<3:preview.alpha_composite(shields.crop((i*64,0,(i+1)*64,64)),(i*64,0))
preview.resize((1024,256),Image.Resampling.NEAREST).convert('RGB').save(ART/'Shield-States-Preview.png')
(ART/'Manifest.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps([{k:x[k] for k in ['name','source_size','source_alpha_extrema','size']} for x in manifest]))
