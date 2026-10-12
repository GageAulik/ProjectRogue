"""Independent dimensional asset preparation and exact construction diagnostics.

Generated artwork is never painted by this script. Guide drawing is original
code-native diagnostic geometry. Source preparation is limited to nearest
aspect-preserving sampling and transparent canvas padding.
"""
from pathlib import Path
import argparse,json,hashlib,math,shutil
from PIL import Image,ImageDraw

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'ArtSource/LobbyRestart/DimensionalPass'
EVIDENCE=ROOT/'Saved/Validation/ApprovedConcept-20261009/DimensionalPass'
DEST='/Game/Art/LobbyRestart/DimensionalPass'
DENSITY=2.34375
SQ=math.sqrt(.5);SIN=math.sin(math.radians(50));COS=math.cos(math.radians(50));ANGLE=math.degrees(math.atan(SIN))

def write_json(p,data):
    p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

SPECS={'Monument':[160,200],'Library':[112,128],'Equipment':[144,128],'Merchant':[160,144],'Chest':[80,64],'Portal':[96,160]}

def retain_exact(source,name,kind):
    source=Path(source);source=(ART/source).resolve() if not source.is_absolute() else source.resolve();assert source.is_file(),source
    if source.is_relative_to(ART.resolve()):return source
    path=ART/'Originals'/f'{name}-{sha(source)[:12]}-{kind}{source.suffix.lower()}'
    path.parent.mkdir(parents=True,exist_ok=True)
    if path.exists():assert sha(path)==sha(source),'Retained source identity conflict'
    else:shutil.copyfile(source,path)
    return path

def default_inputs():
    return dict(stage='New dimensional lobby pass; generated sources and anchors pending',mode='built-in image_gen owned by root; this helper never generates/repaints artwork',shared_world_units_per_native_pixel=DENSITY,assets=[dict(name=name,native_canvas=size,source=None,generation_record=None,ground_pivot_source_pixels=None,ground_pivot_source_uv=None,anchor_provenance='PENDING actual generated source foot measurement; never infer from alpha bottom',gutter_pixels=4,crop_alpha_nonzero=True,depth_guides=[],source_angle_review='pending independent actual source/native traces') for name,size in SPECS.items()])

def prepare_one(entry):
    name=entry['name'];assert name in SPECS,name
    source=retain_exact(entry['source'],name,'Original');record=entry.get('generation_record')
    assert record,'Exact generation prompt/record must be retained before production preparation'
    record=retain_exact(record,name,'GenerationRecord');original=Image.open(source)
    assert 'A' in original.getbands(),'Source needs generated true alpha; helper will not remove a painted background'
    src=original.convert('RGBA');alpha=src.getchannel('A');bounds=alpha.getbbox();assert bounds and alpha.getextrema()[0]==0,'Source lacks isolated transparent gutter'
    canvas=tuple(entry.get('native_canvas',SPECS[name]));assert len(canvas)==2 and all(v>8 for v in canvas)
    gutter=int(entry.get('gutter_pixels',4));assert gutter>=2
    crop=bounds if entry.get('crop_alpha_nonzero',True) else (0,0,*src.size)
    cw,ch=crop[2]-crop[0],crop[3]-crop[1];scale=min((canvas[0]-2*gutter)/cw,(canvas[1]-2*gutter)/ch)
    left=(canvas[0]-cw*scale)/2;top=(canvas[1]-ch*scale)/2
    affine=(1/scale,0,crop[0]-left/scale,0,1/scale,crop[1]-top/scale)
    # One isotropic transform avoids a width/height stretch from independently
    # rounded resize dimensions. Original RGBA values are point sampled only.
    native=src.transform(canvas,Image.Transform.AFFINE,affine,resample=Image.Resampling.NEAREST,fillcolor=(0,0,0,0))
    point=entry.get('ground_pivot_source_pixels')
    if point is None:
        uv=entry.get('ground_pivot_source_uv');assert uv is not None,'Actual source ground pivot is required; alpha bottom is not an automatic pivot'
        point=[uv[0]*src.width,uv[1]*src.height]
    assert len(point)==2 and all(isinstance(v,(int,float)) for v in point)
    anchor=[left+(point[0]-crop[0])*scale,top+(point[1]-crop[1])*scale]
    assert 0<=anchor[0]<=canvas[0] and 0<=anchor[1]<=canvas[1],'Ground pivot would fall outside prepared canvas'
    target=ART/f'{name}Native.png'
    if target.exists():
        history=EVIDENCE/'PreviousNatives'/f'{name}-{sha(target)[:12]}.png';history.parent.mkdir(parents=True,exist_ok=True)
        if not history.exists():shutil.copyfile(target,history)
    original_path=Path(entry['source']);original_path=ART/original_path if not original_path.is_absolute() else original_path
    native.save(target);assert sha(source)==sha(original_path),'Original source changed during preparation'
    alphabounds={str(t):list(native.getchannel('A').point(lambda a:255 if a>=t else 0).getbbox() or []) for t in (1,128,254)}
    rgba=list(native.getdata());opaque=[p for p in rgba if p[3]>=128];pairs=equal=0
    for y in range(canvas[1]):
        for x in range(canvas[0]-1):
            a,b=rgba[y*canvas[0]+x:y*canvas[0]+x+2]
            if a[3]>=128 and b[3]>=128:pairs+=1;equal+=a==b
    guides=[]
    for guide in entry.get('depth_guides',[]):
        p,q=guide['source_start'],guide['source_end'];a=[left+(p[0]-crop[0])*scale,top+(p[1]-crop[1])*scale];b=[left+(q[0]-crop[0])*scale,top+(q[1]-crop[1])*scale]
        guides.append({**guide,'native_start':a,'native_end':b,'angle_degrees':math.degrees(math.atan2(b[1]-a[1],b[0]-a[0])),'method':'Provided actual-source endpoint record mapped isotropically; not an automatic source-angle approval'})
    evidence=EVIDENCE/f'{name}-Preparation';evidence.mkdir(parents=True,exist_ok=True);preview=Image.new('RGBA',canvas,(23,27,34,255));preview.alpha_composite(native);preview=preview.convert('RGB').resize((canvas[0]*4,canvas[1]*4),Image.Resampling.NEAREST);d=ImageDraw.Draw(preview);ax,ay=[v*4 for v in anchor];d.line((ax-9,ay,ax+9,ay),fill=(103,237,153),width=2);d.line((ax,ay-9,ax,ay+9),fill=(103,237,153),width=2);preview.save(evidence/'Native-Anchor-Inspection.png')
    data=dict(name=name,status='Prepared; independent source/native perspective and actual runtime review pending',source=str(source.relative_to(ART)),source_path=str(source),source_sha256=sha(source),source_dimensions=list(src.size),generation_record=str(record.relative_to(ART)),generation_record_path=str(record),generation_record_sha256=sha(record),production=target.name,production_path=str(target),production_sha256=sha(target),native_dimensions=list(canvas),asset=DEST+'/T_Dimensional'+name,material=DEST+'/M_DimensionalSprite',gutter_pixels=gutter,preparation={'operation':'Nearest-only single isotropic affine sampling, optional alpha-bound crop and transparent padding; no paint/color/alpha threshold edits','crop_source':list(crop),'uniform_scale':scale,'content_offset_native':[left,top],'native_to_source_affine':list(affine),'coordinate_convention':'Continuous top-left image boundary coordinates; pixel centers lie atn+0.5','aspect_stretch':False},source_ground_pivot_pixels=point,ground_pivot_native=anchor,ground_pivot_uv=[anchor[0]/canvas[0],anchor[1]/canvas[1]],anchor_provenance=entry['anchor_provenance'],alpha_bounds=alphabounds,alpha_bounds128=alphabounds['128'],native_alpha_values=len(set(p[3] for p in rgba)),billboard_world_size=[canvas[0]*DENSITY,canvas[1]*DENSITY],world_units_per_native_pixel=DENSITY,filter='nearest',mipmaps=False,address='clamp',srgb=True,alpha_preserved=True,source_pixel_painting=False,pixel_cluster_observations={'opaque_rgb_colors':len(set(p[:3] for p in opaque)),'adjacent_opaque_horizontal_equal_rgba_fraction':equal/pairs if pairs else None,'scope':'Measured prepared native pixels only; these counts do not prove the generator authored an exact low-resolution lattice'},depth_guides=guides,source_angle_review=entry.get('source_angle_review','pending'),evidence=str(evidence/'Native-Anchor-Inspection.png'))
    write_json(evidence/'Preparation-Record.json',data);return data

def prepare_assets(config,only):
    inputs=json.loads(config.read_text(encoding='utf-8-sig'));oldpath=ART/'Dimensional-Art-Manifest.json';old=json.loads(oldpath.read_text()) if oldpath.exists() else {'textures':[]};rows={e['name']:e for e in old['textures']};prepared=[]
    for entry in inputs['assets']:
        if only and entry['name'] not in only:continue
        if not entry.get('source'):continue
        row=prepare_one(entry);rows[row['name']]=row;prepared.append(row['name'])
    ordered=[rows[name] for name in SPECS if name in rows]
    for row in ordered:assert sha(ART/row['production'])==row['production_sha256'],'Retained native differs from manifest'
    record=dict(stage='Dimensional complete2.5D asset pipeline; no visual acceptance claim',mode='Generated originals + exact records retained; script performs import preparation only',input_record=str(config),input_sha256=sha(config),generator=str(Path(__file__).resolve()),generator_sha256=sha(Path(__file__)),material=DEST+'/M_DimensionalSprite',shared_world_units_per_native_pixel=DENSITY,textures=ordered,pending_names=[name for name in SPECS if name not in rows],guide='Guides/Monument-Projection160x200.png',source_or_existing_production_art_repainted=False,engine_import_performed=False)
    write_json(oldpath,record);write_json(EVIDENCE/'Prepared-Assets-Report.json',record);return record,prepared

def monument_guide():
    size=(160,200);foot=(80,140);scale=1/DENSITY
    def project(p):
        x,y,z=p;return [foot[0]+scale*SQ*(x+y),foot[1]-scale*(SQ*SIN*(x-y)+COS*z)]
    image=Image.new('RGB',size,'white');d=ImageDraw.Draw(image)
    for x in range(0,size[0],4):d.line((x,0,x,size[1]-1),fill=(244,244,244))
    for y in range(0,size[1],4):d.line((0,y,size[0]-1,y),fill=(244,244,244))
    # Cuboids are exact scaffolds for real architectural edges, not a style
    # requirement for chipped stone, drapery or carved organic ornament.
    boxes=[('LowerPlinth',[0,0,6],[260,180,12]),('MiddleStep',[0,0,18.5],[235,145,13]),('UpperPedestal',[0,0,30],[212,105,10]),
           ('InsetMonument',[0,-14,181],[186,18,264]),('LeftFrame',[-105,0,189],[24,54,302]),('RightFrame',[105,0,189],[24,54,302]),('TopLintel',[0,0,349],[230,68,18])]
    components=[];traces=[];allpoints=[]
    for index,(name,c,s) in enumerate(boxes):
        x0,y0,z0=[c[i]-s[i]/2 for i in range(3)];x1,y1,z1=[c[i]+s[i]/2 for i in range(3)]
        vertices=[[x0,y0,z0],[x1,y0,z0],[x1,y1,z0],[x0,y1,z0],[x0,y0,z1],[x1,y0,z1],[x1,y1,z1],[x0,y1,z1]]
        points=[project(v) for v in vertices];rp=[[round(v) for v in p] for p in points];allpoints+=points
        for ids,color in [([0,3,7,4],(177,177,177)),([3,2,6,7],(207,207,207)),([4,5,6,7],(233,233,233))]:
            d.polygon([tuple(rp[i]) for i in ids],fill=color,outline=(58,58,58))
        for axis,a,b in [('WorldX',7,6),('WorldY',4,7),('WorldZ',3,7)]:
            p,q=points[a],points[b];ra,rb=rp[a],rp[b];ang=math.degrees(math.atan2(q[1]-p[1],q[0]-p[0]));rangle=math.degrees(math.atan2(rb[1]-ra[1],rb[0]-ra[0]));res=abs(math.sin(math.radians(rangle-ang))*math.dist(ra,rb))
            traces.append(dict(id=f'{name}-{axis}',axis=axis,world_start=vertices[a],world_end=vertices[b],native_start=p,native_end=q,raster_start=ra,raster_end=rb,analytic_angle_degrees=ang,raster_angle_degrees=rangle,raster_transverse_endpoint_residual_pixels=res))
        if index in (0,6):
            for corner in range(4,8):
                x,y=rp[corner];d.ellipse((x-1,y-1,x+1,y+1),fill='black')
        components.append(dict(name=name,world_center=c,world_size=s,world_vertices=vertices,native_projected_vertices=points,raster_vertices=rp))
    d.ellipse((foot[0]-3,foot[1]-3,foot[0]+3,foot[1]+3),fill='white',outline='black');d.line((foot[0]-5,foot[1],foot[0]+5,foot[1]),fill='black');d.line((foot[0],foot[1]-5,foot[0],foot[1]+5),fill='black')
    assert all(3<=p[0]<size[0]-3 and 3<=p[1]<size[1]-3 for p in allpoints),'Guide scaffold would clip'
    # Independently rounding both endpoints can produce up to sqrt(2) pixels
    # of transverse difference. Record the real value instead of claiming a
    # pixel-perfect construction raster, especially on short capital edges.
    assert max(t['raster_transverse_endpoint_residual_pixels'] for t in traces)<=math.sqrt(2)+1e-6
    path=ART/'Guides/Monument-Projection160x200.png';path.parent.mkdir(parents=True,exist_ok=True);image.save(path)
    data=dict(role='CONSTRUCTION_DIAGNOSTIC_ONLY; never production/imported artwork',native_canvas=list(size),opaque_white_background=True,grayscale_only=True,pixel_grid_spacing=4,camera_pitch=-50,camera_yaw=-45,ground_axes_degrees=[-ANGLE,ANGLE],world_to_screen_rows=[[SQ,SQ,0],[-SQ*SIN,SQ*SIN,-COS]],projection_pixels_per_world_unit=scale,shared_world_units_per_native_pixel=DENSITY,ground_center_world=[0,0,0],ground_center_native=list(foot),ground_center_uv=[foot[0]/size[0],foot[1]/size[1]],ground_center_note='Crosshair is the true ground-center, not the frontmost visible base corner. Generated artwork requires its own explicitly measured anchor.',components=components,traces=traces,full_scaffold_native_bounds=[min(p[0] for p in allpoints),min(p[1] for p in allpoints),max(p[0] for p in allpoints),max(p[1] for p in allpoints)],guide_sha256=sha(path),acceptance_limit='Mathematical input scaffold only. It does not certify generated source/native edges, source style or runtime projection/placement.')
    data['maximum_independently_rounded_endpoint_residual_native_pixels']=max(t['raster_transverse_endpoint_residual_pixels'] for t in traces)
    data['raster_uncertainty_note']='Each projected corner is independently rounded to a native pixel; two-endpoint transverse differences may reachsqrt(2) pixels. Analytic coordinates supply the exact axes. No source/native output pass is inferred from this guide.'
    write_json(path.with_suffix('.json'),data)
    EVIDENCE.mkdir(parents=True,exist_ok=True);image.resize((960,1200),Image.Resampling.NEAREST).save(EVIDENCE/'Monument-Guide-Review960x1200.png')
    return path,data

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--guide-only',action='store_true');parser.add_argument('--config',type=Path,default=ART/'Preparation-Inputs.json');parser.add_argument('--only',nargs='*',choices=list(SPECS));args=parser.parse_args()
    protected=json.loads((ROOT/'ArtSource/LobbyRestart/LobbyRestart-Manifest.json').read_text());fire=next(e for e in protected['textures'] if e['name']=='Campfire');fire_paths=[ROOT/'ArtSource/LobbyRestart'/fire[k] for k in ('source','production')];before={str(p):sha(p) for p in fire_paths}
    assert before[str(fire_paths[0])]==fire['source_sha256'] and before[str(fire_paths[1])]==fire['production_sha256']
    ART.mkdir(parents=True,exist_ok=True);path,data=monument_guide()
    if not args.config.exists():write_json(args.config,default_inputs())
    if args.guide_only:prepared=[];pending=list(SPECS)
    else:record,prepared=prepare_assets(args.config,args.only);pending=record['pending_names']
    after={str(p):sha(p) for p in fire_paths};assert before==after,'Original fire changed during preparation'
    write_json(EVIDENCE/'Protected-Fire-Check.json',{'before':before,'after':after,'unchanged':True})
    print(json.dumps({'guide':str(path),'record':str(path.with_suffix('.json')),'ground_center_native':data['ground_center_native'],'preparation_inputs':str(args.config),'prepared':prepared,'pending':pending,'original_fire_unchanged':True},indent=2))

if __name__=='__main__':main()
