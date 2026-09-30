"""Produce a browser-only material sampling preview; original PNGs stay unchanged."""
from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
data=json.loads((root/'ArtSource/Evolutions/ArtMeasurements.json').read_text())
html='''<!doctype html><meta charset="utf-8"><title>Evolution sampling review</title>
<style>body{background:#171b1b;color:#e5dccb;font:16px Georgia;margin:24px}h1{font-size:25px}section{display:flex;align-items:center;gap:20px;border-top:1px solid #484640;height:132px}h2{width:165px;font-size:17px;font-weight:normal}canvas{image-rendering:pixelated;background:#252d28;width:116px;height:116px}p{max-width:1000px;line-height:1.5}</style>
<h1>Evolution authored forms — material sampling preview</h1><p>Every pose uses the production crop, alpha threshold and 32/48-pixel detail budget. This inspection detects clipped frames and source bleed; it is not an in-game capture or gameplay acceptance.</p><div id="forms"></div>
<script>const data=DATA;
function load(src){return new Promise((ok,no)=>{const i=new Image;i.onload=()=>ok(i);i.onerror=no;i.src=src})}
(async()=>{const imgs={};for(const s of data.sources)imgs[s.texture]=await load(s.filename);
for(const f of data.forms){let section=document.createElement('section'),title=document.createElement('h2');title.textContent=f.name;section.append(title);
let image=imgs[f.texture],source=document.createElement('canvas');source.width=image.width;source.height=image.height;source.getContext('2d').drawImage(image,0,0);let rgba=source.getContext('2d').getImageData(0,0,image.width,image.height).data;
for(const frame of f.frames){let [x,y,w,h]=frame.canvas,[x0,y0,x1,y1]=frame.bounds,A=w/h,[gx,gy]=f.canvas_grid;const small=document.createElement('canvas');small.width=gx;small.height=gy;let c=small.getContext('2d'),pixels=c.createImageData(gx,gy);
for(let sy=0;sy<gy;sy++)for(let sx=0;sx<gx;sx++){const px=Math.floor(x+(sx+.5)/gx*w),py=Math.floor(y+(sy+.5)/gy*h);if(px<x0||px>=x1||py<y0||py>=y1||px<0||py<0||px>=image.width||py>=image.height||(frame.exclude||[]).some(r=>px>=r[0]&&py>=r[1]&&px<r[2]&&py<r[3]))continue;const p=(py*image.width+px)*4,q=(sy*gx+sx)*4;if(rgba[p+3]<=140)continue;pixels.data.set([rgba[p],rgba[p+1],rgba[p+2],255],q)}c.putImageData(pixels,0,0);
const out=document.createElement('canvas');out.width=116;out.height=116;const draw=out.getContext('2d');draw.imageSmoothingEnabled=false;const dh=Math.min(108,108/A),dw=dh*A;draw.drawImage(small,(116-dw)/2,112-dh,dw,dh);section.append(out)}document.querySelector('#forms').append(section)}window.previewReady=true})();</script>'''
(root/'ArtSource/Evolutions/SamplingPreview.html').write_text(html.replace('DATA',json.dumps(data)))
print('Wrote ArtSource/Evolutions/SamplingPreview.html')
