"""Check source identity, measured bounds, and meaningful sampled frame changes."""
from pathlib import Path
import hashlib,json
import numpy as np
from PIL import Image
root=Path(__file__).resolve().parents[1];folder=root/'ArtSource/Evolutions'
data=json.loads((folder/'ArtMeasurements.json').read_text());images={};checks=0
for s in data['sources']:
    p=folder/s['filename'];assert hashlib.sha256(p.read_bytes()).hexdigest()==s['sha256'];checks+=1
    im=Image.open(p);assert im.mode=='RGBA' and im.size==(s['width'],s['height']);checks+=1
    images[s['texture']]=np.asarray(im)
    assert (images[s['texture']][:,:,3]==0).sum()>im.width*im.height*.2;checks+=1
for f in data['forms']:
    im=images[f['texture']];sw,sh=f['source_size'];canvas=set();hashes=set();opaque=[]
    assert len(f['frames'])==4 and f['grid']==(32 if f['name']=='DivineSpark' else 48);checks+=1
    for frame in f['frames']:
        x,y,w,h=frame['canvas'];x0,y0,x1,y1=frame['bounds']
        assert 0<=x0<x1<=sw and 0<=y0<y1<=sh;checks+=1
        assert x<=x0 and y<=y0 and x+w>=x1 and y+h>=y1;checks+=1
        canvas.add((w,h));gx,gy=f['canvas_grid']
        if f['name'] in ['LamentShade','HadesWolf']:
            body_height=231 if f['name']=='LamentShade' else 192
            assert 31<=body_height/h*gy<=33;checks+=1
            # Standing silhouette remains within 48x48; only attack reach adds width.
            standing=f['frames'][0]['bounds']
            assert (standing[2]-standing[0])/w*gx<=48 and (standing[3]-standing[1])/h*gy<=48;checks+=1
        else:assert max(gx,gy)<=f['grid'];checks+=1
        xx=np.floor(x+(np.arange(gx)+.5)/gx*w).astype(int);yy=np.floor(y+(np.arange(gy)+.5)/gy*h).astype(int)
        sampled=im[np.clip(yy,0,sh-1)[:,None],np.clip(xx,0,sw-1)[None,:]].copy()
        valid=(xx[None,:]>=x0)&(xx[None,:]<x1)&(yy[:,None]>=y0)&(yy[:,None]<y1)&(sampled[:,:,3]>140)
        for cx0,cy0,cx1,cy1 in frame.get('exclude',[]):valid &= ~((xx[None,:]>=cx0)&(xx[None,:]<cx1)&(yy[:,None]>=cy0)&(yy[:,None]<cy1))
        sampled[~valid]=0;sampled[valid,3]=255;hashes.add(hashlib.sha256(sampled.tobytes()).hexdigest());opaque.append(int(valid.sum()))
        assert valid.sum()>=20,(f['name'],opaque);checks+=1
    assert len(canvas)==1,(f['name'],canvas);checks+=1
    assert len(hashes)==4,(f['name'],'repeated sampled poses');checks+=1
report={'checks':checks,'forms':len(data['forms']),'frames':sum(len(f['frames']) for f in data['forms']),
    'source_hashes_match':True,'all_four_poses_distinct_after_sampling':True,'actual_game_visual_acceptance':False}
(folder/'SamplingChecks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
