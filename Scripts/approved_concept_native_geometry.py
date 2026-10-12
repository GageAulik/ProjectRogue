"""Original native pixel surfaces and analytic structural guides for approved lobby.

No Unreal launch/import, generated-image repaint, or reference-game pixel extraction.
Only scalar palette samples are read from the user-approved concept. Production
textures are drawn directly at 64/192 pixels; enlargements are diagnostics only.
"""
from pathlib import Path
from collections import Counter
import argparse, hashlib, json, math, random
from PIL import Image, ImageDraw, ImageFont

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'ArtSource/LobbyRestart/ApprovedConcept'
EVIDENCE=ROOT/'Saved/Validation/ApprovedConcept-20261009/NativeSurfaces02'
REFERENCE=ROOT/'ArtSource/ArtDirection/LobbyRestart-Approved-Concept-20261009.png'
REFERENCE_SHA='cdf20b6dd78f5130c15110b8ee3bd7e4df00fb40d1af2f930e02ec668c8bb740'
DENSITY=2.34375
PITCH=50.;SIN=math.sin(math.radians(PITCH));COS=math.cos(math.radians(PITCH));SQ=math.sqrt(.5)
ANGLE=math.degrees(math.atan(SIN))
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def font(n,b=False):return ImageFont.truetype(r'C:\Windows\Fonts\arialbd.ttf' if b else r'C:\Windows\Fonts\arial.ttf',n)
def clamp(c):return tuple(max(0,min(255,round(v))) for v in c)
def shift(c,v):return clamp([x+v for x in c])
def median(a):
    a=sorted(a);return a[len(a)//2]
def pixels(im):return list(im.get_flattened_data()) if hasattr(im,'get_flattened_data') else list(im.getdata())
def json_write(path,data):path.write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')

def sample_palette():
    assert digest(REFERENCE)==REFERENCE_SHA,'Approved concept identity changed'
    ref=Image.open(REFERENCE).convert('RGB')
    rois={'quiet_floor':[420,405,525,490],'rear_stone':[479,152,516,283],'mosaic_inlay':[807,475,963,600]}
    samples={}
    for name,box in rois.items():
        region=ref.crop(box)
        colors=pixels(region)
        if name=='mosaic_inlay':colors=[c for c in colors if 65<=c[0]<=175 and 65<=c[1]<=175 and c[2]>=50 and c[0]>=c[2]-5 and abs(c[0]-c[1])<25]
        else:colors=[c for c in colors if c[2]>=c[1]+2 and c[2]>=c[0]+7 and max(c)<130]
        assert len(colors)>40,(name,'Insufficient palette sample')
        samples[name]={'source_rectangle':box,'selection_rule':'Muted blue stone only' if name!='mosaic_inlay' else 'Low-chroma warm gray inlay only','sample_count':len(colors),'median_rgb':[median([c[i] for c in colors]) for i in range(3)],'common_quantized_8_rgb':[list(c) for c,n in Counter(tuple((v//8)*8 for v in c) for c in colors).most_common(5)]}
    base=tuple(samples['quiet_floor']['median_rgb']);stone=tuple(samples['rear_stone']['median_rgb']);inlay=tuple(samples['mosaic_inlay']['median_rgb'])
    # Limit the floor/stone source to the approved dark material family. A
    # scalar-color adjustment is not copying/repainting the concept's pixels.
    base=clamp([min(47,base[0]),min(57,base[1]),min(75,base[2])])
    stone=clamp([max(23,min(45,stone[0])),max(31,min(58,stone[1])),max(44,min(78,stone[2]))])
    inlay=clamp([min(111,inlay[0]),min(113,inlay[1]),min(111,inlay[2])])
    # The chosen art's stone inlay is muted cool grey, not bright ivory. These
    # authored category colors derive from scalar samples only, not pixel edits.
    quiet_inlay=clamp([min(86,inlay[0]-14),min(87,inlay[1]-6),min(96,inlay[2]+4)])
    quiet_border=clamp([quiet_inlay[0]-12,quiet_inlay[1]-10,quiet_inlay[2]-8])
    palette={'floor_joint':shift(base,-11),'floor_deep':shift(base,-6),'floor_base':base,'floor_lift':shift(base,5),'floor_worn':shift(base,10),
             'stone_joint':shift(stone,-14),'stone_shadow':shift(stone,-7),'stone_base':stone,'stone_lift':shift(stone,7),'stone_edge':shift(stone,15),
             'inlay_shadow':shift(quiet_inlay,-11),'inlay_base':quiet_inlay,'inlay_lift':shift(quiet_inlay,5),'inlay_worn':shift(quiet_inlay,8),'border_base':quiet_border,
             'bronze_dark':(60,47,33),'bronze_dull':(86,70,47)}
    return palette,dict(reference_path=str(REFERENCE),reference_sha256=REFERENCE_SHA,reference_dimensions=list(ref.size),read_only_scalar_color_samples=samples,production_pixel_source='Original procedural native drawing; no image pixels copied')

def rectangular_surface(palette,seed,stone=False,size=64,world_size=150.):
    """Original direct native rectangles/patches; no sampled bitmap intermediate."""
    rng=random.Random(seed);im=Image.new('RGB',(size,size),palette['stone_base' if stone else 'floor_joint']);draw=ImageDraw.Draw(im);regions=[]
    if stone:
        # Massive worn slate faces have no baked brick courses. Mesh geometry
        # supplies the real joints, corners and fluting in the chosen camera.
        patches=[([(3,7),(19,3),(26,15),(21,28),(8,31),(3,20)],-5),
                 ([(29,3),(52,7),(59,23),(46,30),(32,23)],4),
                 ([(7,34),(24,29),(36,41),(28,58),(11,58),(4,47)],2),
                 ([(36,32),(55,29),(61,43),(53,58),(35,58),(30,48)],-4)]
        for poly,value in patches:draw.polygon(poly,fill=shift(palette['stone_base'],value))
        for _ in range(21):
            x=rng.randrange(3,59);y=rng.randrange(3,59);w=rng.randrange(2,6);h=rng.randrange(1,4)
            c=shift(palette['stone_base'],rng.choice([-6,-3,3,6]));draw.rectangle((x,y,min(61,x+w),min(61,y+h)),fill=c)
        for line in [[(7,9),(12,13),(12,19),(17,23),(18,30)],[(44,33),(42,39),(46,44),(46,50),(51,55)],[(12,19),(7,22)]]:
            draw.line(line,fill=palette['stone_shadow'],width=1)
        draw.line([(8,9),(13,13),(13,17)],fill=shift(palette['stone_base'],5),width=1)
        draw.polygon([(30,10),(34,10),(34,12),(31,13)],fill=palette['stone_lift'])
        draw.polygon([(24,48),(29,47),(31,49),(28,52),(24,51)],fill=palette['stone_shadow'])
        regions.append({'native_xywh':[0,0,64,64],'appearance':'Continuous monolithic slate; four broad worn patches, sparse coarse chips and three branching surface cracks; zero brick/mortar rails'})
    else:
        # Direct native paving sized in physical coordinates, with approximately
        # 35--42world-unit slabs. Mosaic background uses this same authoring
        # function at its own native pitch; the material masks in the actual
        # surrounding floor to guarantee continuous phase/grade in-game.
        heights=[15,17,16,16];widths=[15,17,14,18];pitch=150./64;scale=(size/world_size)*pitch
        origin=0. if size==64 else -world_size/(2*pitch)
        def xy(x,y):return round((x-origin)*scale),round((y-origin)*scale)
        for ty in range(math.floor(origin/64)-1,math.ceil((origin+size/scale)/64)+1):
            for tx in range(math.floor(origin/64)-1,math.ceil((origin+size/scale)/64)+1):
                local=random.Random(seed);yy=0
                for row,h in enumerate(heights):
                    xx=-7 if row%2 else 0
                    for w in widths+[15]:
                        c=shift(palette['floor_base'],local.choice([-4,-2,0,2,4]));x=tx*64+xx;y=ty*64+yy
                        a,b=xy(x+1,y+1),xy(x+w-1,y+h-1);draw.rectangle((*a,*b),fill=c)
                        wa,wb=xy(x+3,y+3),xy(x+w-4,y+h-4)
                        draw.polygon([wa,(wb[0],wa[1]),(wb[0]-2,wb[1]-1),(wa[0]+2,wb[1])],fill=shift(c,local.choice([-2,2,3])))
                        if local.random()<.65:draw.line([xy(x+3,y+1),xy(x+w-3,y+1)],fill=palette['floor_lift'],width=1)
                        if local.random()<.48:draw.line([xy(x+3,y+h-1),xy(x+w-3,y+h-1)],fill=palette['floor_deep'],width=1)
                        for _ in range(4):
                            kx=x+local.randrange(3,max(4,w-3));ky=y+local.randrange(3,max(4,h-3));p,q=xy(kx,ky),xy(kx+local.choice([1,2]),ky+1)
                            draw.rectangle((*p,*q),fill=shift(c,local.choice([-4,4])))
                        if local.random()<.30:
                            cr=[xy(x+w-4,y+2),xy(x+w-5,y+5),xy(x+w-3,y+7)];draw.line(cr,fill=palette['floor_deep'],width=1)
                        if tx==0 and ty==0:regions.append({'native_xywh':[xx%64,yy,w,h],'appearance':'Large worn cardinal slab; broad blue slate patch, sparse chips/cracks'})
                        xx+=w
                    yy+=h
    # Match wrapping edge samples without a dark rail on monolithic stone.
    if size==64:
        px=im.load()
        for k in range(64):
            if stone:px[0,k]=px[63,k]=palette['stone_base'];px[k,0]=px[k,63]=palette['stone_base']
            else:px[0,k]=px[63,k]=palette['floor_joint'];px[k,0]=px[k,63]=palette['floor_joint']
    return im,regions

def mosaic(palette,seed,world_size=398.,paving_seed=20261009):
    rng=random.Random(seed);n=192;im,_=rectangular_surface(palette,paving_seed,size=n,world_size=world_size);draw=ImageDraw.Draw(im)
    # The base is authored as large worn blue slate, not a dark micro-tesserae
    # carpet. A separate white-inlay/black-base mask lets the engine use the
    # actual physical paving UV, phase, lighting and grade behind the ornament.
    mask=Image.new('L',(n,n));md=ImageDraw.Draw(mask)
    md.rectangle((7,7,184,184),outline=255,width=1);md.rectangle((25,25,166,166),outline=255,width=1)
    # Ten 14-native-pixel Greek-key cells per side. Corner elbows remain clear.
    path=[(0,1),(12,1),(12,12),(2,12),(2,5),(8,5),(8,9),(5,9)]
    def border_point(side,x,y):
        return [(26+x,10+y),(181-y,26+x),(165-x,181-y),(10+y,165-x)][side]
    for side in range(4):
        for cell in range(10):md.line([border_point(side,x+cell*14,y) for x,y in path],fill=255,width=1)
    for side in range(4):
        def turn(p):
            x,y=p
            return [(x,y),(191-y,x),(191-x,191-y),(y,191-x)][side]
        md.line([turn(p) for p in [(11,23),(11,11),(23,11)]],fill=255,width=1)
    motif=Image.new('L',(n,n));m=ImageDraw.Draw(motif)
    # Canonical motif is right/down. (+U,+V) is headward under confirmed U=X,V=-Y.
    s=1.00
    matrix=[[SQ*s,-SQ*s],[-SQ*s,-SQ*s]]
    def uv(p):return (round(95.5+matrix[0][0]*p[0]+matrix[0][1]*p[1]),round(95.5+matrix[1][0]*p[0]+matrix[1][1]*p[1]))
    def line(points,width=3):m.line([uv(p) for p in points],fill=255,width=width)
    def poly(points):m.polygon([uv(p) for p in points],fill=255)
    # Three upward prongs, transverse junction and a flat inset staff.
    line([(0,-56),(-1,-30),(0,-4),(0,24),(1,54)],4)
    line([(-27,-42),(-28,-25),(-27,-8),(0,-6),(27,-8),(28,-25),(27,-42)],3)
    for xx,yy in [(-27,-44),(0,-58),(27,-44)]:poly([(xx,yy-5),(xx-5,yy+6),(xx,yy+2),(xx+5,yy+6)])
    line([(-8,4),(8,4)],3);line([(-5,14),(5,14)],3);line([(-5,45),(5,45)],3)
    poly([(-4,53),(0,59),(4,53)])
    # Two laurel branches; native leaf polygons stay organic and are not axis boxes.
    branches=[]
    for sign in (-1,1):
        points=[(sign*x,y) for x,y in [(24,52),(34,45),(44,34),(52,18),(56,2),(55,-16),(48,-35)]];line(points,2);branches.append(points)
        for j,(bx,yy) in enumerate([(24,49),(38,40),(48,27),(54,12),(56,-3),(53,-19),(46,-32)]):
            x=sign*bx;y=yy
            reach=[9,12,11,13,11,10,8][j]
            poly([(x,y+4),(x+sign*reach,y-2),(x+sign*(reach-2),y-9),(x+sign*3,y-5)])
            if j not in (0,6):poly([(x,y+1),(x-sign*(reach-1),y-3),(x-sign*5,y-10),(x-sign*1,y-5)])
    # Tesserae shade the inlay without borrowing any approved-image texture pixels.
    pix=im.load();b=mask.load();f=motif.load();inlay_mask=Image.new('L',(n,n));ip=inlay_mask.load()
    for y in range(n):
        for x in range(n):
            if b[x,y] or f[x,y]:
                c=palette['inlay_base'] if f[x,y] else palette['border_base'];tile=((x//2)*13+(y//2)*7)%17
                if tile in (0,1,2):c=shift(c,-7)
                elif tile in (6,11):c=shift(c,3)
                # Chipped gaps expose the same floor rather than glowing glyphs.
                if (x+y*3)%61==0 or (x*7+y*11)%173==0:continue
                pix[x,y]=c;ip[x,y]=255
    # Flat bronze collar accents are small and subdued, not glowing metal.
    for a,bp in [((-5,14),(5,14)),((-5,45),(5,45))]:draw.line((uv(a),uv(bp)),fill=palette['bronze_dull'],width=2)
    for a,bp in [((-5,14),(5,14)),((-5,45),(5,45))]:ImageDraw.Draw(inlay_mask).line((uv(a),uv(bp)),fill=255,width=2)
    return im,inlay_mask,dict(motif='Exactly three-pronged trident with two organic laurel branches and quieter Greek meander square border; flat worn stone inlay',
                   canonical_to_native_uv_matrix=matrix,canonical_center_native=[95.5,95.5],head_direction_uv=[SQ,SQ],
                   physical_uv={'u':'worldX/side + 0.5','v':'0.5 - worldY/side'},
                   head_direction_world=[SQ,-SQ,0],projected_head_direction='screen up; both side prongs preserved',
                   border_native_rect=[7,7,184,184],inner_border_native_rect=[25,25,166,166],border_line_native_width=1,motif_scale_relative_to_first_revision=1/.76,
                   ground_base='Large blue paving slabs, directly authored at native192. Runtime uses actual world-coordinate paving behind inlay mask for continuous grade, phase and lighting.',
                   inlay_mask='ApprovedMosaicMask192: black0 background, white255 actual inlay; chipped gaps0; nearest/native only',inlay_visible_native_bounds=list(inlay_mask.getbbox()),
                   ornament_is_not_a_mesh='All trident/laurel/meander detail is flush color inlay; no raised staff, void or emissive rune')

def project(p,scale=1.,center=(0.,0.)):
    x,y,z=p;return (center[0]+scale*SQ*(x+y),center[1]-scale*(SQ*SIN*(x-y)+COS*z))
def box_faces(size,z0=0.):
    w,d,h=size;x=w*.5;y=d*.5
    verts=[[-x,-y,z0],[x,-y,z0],[x,y,z0],[-x,y,z0],[-x,-y,z0+h],[x,-y,z0+h],[x,y,z0+h],[-x,y,z0+h]]
    # -X,+Y and top are seen from the retained camera's location (-X,+Y,+Z);
    # guides display the faces with visibility sorted, not a production shader.
    return verts,[(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(4,5,6,7)]
def billboard_guide():
    n=(192,224);im=Image.new('RGBA',n);d=ImageDraw.Draw(im);scale=.72;center=(96,184);traces=[]
    stack=[([116,92,12],0),([97,78,12],12),([63,46,235],24),([86,67,13],259)]
    colors=[(44,66,85,110),(50,80,96,125),(58,78,101,110),(68,99,119,110),(79,115,132,100)]
    for level,(size,z0) in enumerate(stack):
        verts,faces=box_faces(size,z0)
        for fi in [2,3,4]:
            pts=[project(verts[i],scale,center) for i in faces[fi]];d.polygon([tuple(round(v) for v in p) for p in pts],fill=colors[fi],outline=(65,204,227,220))
        for key,a,b in [('X',4,5),('Y',4,7),('Z',0,4)]:
            p,q=project(verts[a],scale,center),project(verts[b],scale,center);rp,rq=[round(v) for v in p],[round(v) for v in q]
            d.line((tuple(rp),tuple(rq)),fill=(114,239,164,255) if key!='Z' else (255,183,88,255),width=1)
            angle=math.degrees(math.atan2(q[1]-p[1],q[0]-p[0]));ra=math.degrees(math.atan2(rq[1]-rp[1],rq[0]-rp[0]));length=math.dist(rp,rq)
            traces.append(dict(id=f'Level{level}-{key}',world_start=verts[a],world_end=verts[b],analytic_native_endpoints=[p,q],raster_native_endpoints=[rp,rq],analytic_angle_degrees=angle,raster_angle_degrees=ra,raster_angle_deviation_degrees=abs(ra-angle),native_transverse_residual_pixels=abs(math.sin(math.radians(ra-angle))*length),method='Analytic projection and deterministic endpoint rounding; not manual image tracing or in-engine validation'))
    return im,dict(native_dimensions=list(n),alpha_true=True,projection_center_native=list(center),projection_pixels_per_world_unit=scale,geometry_stack=stack,traces=traces,grounded_anchor_world=[0,0,0],grounded_anchor_native=list(center),grounded_anchor_uv=[center[0]/n[0],center[1]/n[1]],alpha128_bounds=list(im.getchannel('A').point(lambda a:255 if a>=128 else 0).getbbox()),visible_faces=['negativeX','positiveY','positiveZ'],note='Transparent construction scaffold for generator input. Genuine straight mesh edges only; organic decoration need not follow this cage. Ground center is distinct from the projected front-base alpha bottom; preserve the explicit anchor.')

def projected_mosaic(paving,mos,side,mask=None):
    n=(640,360);out=Image.new('RGB',n,(11,15,24));px=out.load();pp=paving.load();mp=mos.load();mm=mask.load() if mask else None;scale=640/1500;center=(320,180)
    for y in range(n[1]):
        for x in range(n[0]):
            sx=(x+.5-center[0])/scale;sy=(y+.5-center[1])/scale
            wx=SQ*sx-SQ*sy/SIN;wy=SQ*sx+SQ*sy/SIN
            if abs(wx)<410 and abs(wy)<410:
                color=pp[int((wx/150%1)*64)%64,int((-wy/150%1)*64)%64]
                if abs(wx)<=side*.5 and abs(wy)<=side*.5:
                    u=min(191,max(0,int((wx/side+.5)*192)));v=min(191,max(0,int((.5-wy/side)*192)))
                    if mm is None or mm[u,v]:color=mp[u,v]
                px[x,y]=color
    corners=[[-side/2,-side/2,0],[side/2,-side/2,0],[side/2,side/2,0],[-side/2,side/2,0]]
    traces=[]
    for i,p in enumerate(corners):
        q=corners[(i+1)%4];a,b=project(p,scale,center),project(q,scale,center);ra,rb=[round(v) for v in a],[round(v) for v in b];ang=math.degrees(math.atan2(b[1]-a[1],b[0]-a[0]));rangle=math.degrees(math.atan2(rb[1]-ra[1],rb[0]-ra[0]));length=math.dist(ra,rb)
        traces.append(dict(id=f'PhysicalMosaicEdge{i}',world_endpoints=[p,q],analytic_native_endpoints=[a,b],raster_endpoints_native=[ra,rb],analytic_angle_degrees=ang,raster_angle_degrees=rangle,unoriented_analytic_axis_degrees=(ang+90)%180-90,unoriented_raster_axis_degrees=(rangle+90)%180-90,raster_transverse_residual_pixels=abs(math.sin(math.radians(rangle-ang))*length),method='Known mathematical ground-square projection; sampled guide edges are not generated-raster or in-engine measurements'))
    return out,dict(native_dimensions=list(n),display_enlargement=3,orthographic_width=1500,viewport=[1920,1080],pixels_per_world_unit=scale,center_native=center,mosaic_side_world=side,quad_yaw=0,
                   world_to_screen_rows=[[SQ,SQ,0],[-SQ*SIN,SQ*SIN,-COS]],
                   uv_to_world_rows=[[side,0,-side/2],[0,-side,side/2]],traces=traces,
                   orientation_note='Projection supplies the rigid geometry angle. Production textures are orthographic native faces, without baked isometric edges.',
                   validation_limit='Offline construction proof only; actual runtime camera, collision, material lighting and acceptance require the root in-engine review')

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--seed',type=int,default=20261009);parser.add_argument('--mosaic-side',type=float,default=398.)
    args=parser.parse_args();ART.mkdir(parents=True,exist_ok=True);EVIDENCE.mkdir(parents=True,exist_ok=True)
    previous=json.loads((ROOT/'ArtSource/LobbyRestart/LobbyRestart-Manifest.json').read_text())
    fire=next(a for a in previous['textures'] if a['name']=='Campfire');fire_paths=[ROOT/'ArtSource/LobbyRestart'/fire[k] for k in ('source','production')]
    fire_before={str(p):digest(p) for p in fire_paths}
    assert digest(fire_paths[0])==fire['source_sha256'] and digest(fire_paths[1])==fire['production_sha256']
    palette,provenance=sample_palette();paving,paving_regions=rectangular_surface(palette,args.seed);stone,stone_regions=rectangular_surface(palette,args.seed+1,True);mos,mosmask,motif=mosaic(palette,args.seed+2,args.mosaic_side,args.seed)
    entries=[]
    for name,im,world_size,address in [('ApprovedPaving64',paving,150.,'wrap'),('ApprovedStoneFaces64',stone,150.,'wrap'),('ApprovedMosaic192',mos,args.mosaic_side,'clamp'),('ApprovedMosaicMask192',mosmask,args.mosaic_side,'clamp')]:
        path=ART/(name+'.png');im.save(path)
        entries.append(dict(name=name,production=path.name,production_path=str(path),production_sha256=digest(path),native_dimensions=list(im.size),native_alpha='Binary scalar L mask, opaque0/255 values; no blended edge pixels' if name.endswith('Mask192') else 'Opaque RGB; structural depth/footprint belongs to the mesh',
                            texture_asset='/Game/Art/LobbyRestart/ApprovedConcept/T_'+name,texture_parameter='InlayMaskTexture' if name.endswith('Mask192') else 'AtlasTexture',physical_tile_world_size=world_size,physical_world_units_per_texture_texel=world_size/im.width,
                            billboard_density_reference=DENSITY,filter='nearest',mipmaps=False,srgb=not name.endswith('Mask192'),address=address,
                            authoring='Original pixel drawing directly at native dimensions; no high-resolution intermediate or image resampling',uv_axes={'floor_u':'+worldX','floor_v':'-worldY','vertical_faces':'physical face coordinate / TileWorldSize; V rises opposite Z'},
                            declared_footprint_world=[world_size,world_size],transparent_bounds=None,ground_pivot_uv=[.5,.5]))
    guide,gdata=billboard_guide();gp=ART/'Rigid-Prop-Calibration192x224.png';guide.save(gp);json_write(ART/'Rigid-Prop-Calibration192x224.json',gdata)
    projected,pdata=projected_mosaic(paving,mos,args.mosaic_side,mosmask)
    mosmask.resize((960,960),Image.Resampling.NEAREST).save(EVIDENCE/'Native-Inlay-Mask-960.png')
    projected.save(EVIDENCE/'Projected-Mosaic-Native640x360.png');projected.resize((1920,1080),Image.Resampling.NEAREST).save(EVIDENCE/'Projected-Mosaic-Clean1920.png')
    proof=projected.resize((1920,1080),Image.Resampling.NEAREST);pd=ImageDraw.Draw(proof)
    for t in pdata['traces']:
        a,b=t['analytic_native_endpoints'];pd.line((tuple(v*3 for v in a),tuple(v*3 for v in b)),fill=(83,219,167),width=2)
    pd.rectangle((0,0,1919,68),fill=(16,21,32));pd.text((16,10),'OFFLINE analytic mesh/UV guide · not a game screenshot',font=font(27,True),fill='white');pd.text((16,42),'Physical square border: ±37.45372° · upright trident is flat color inlay · retained camera −50°/−45°',font=font(20),fill=(175,205,218));proof.save(EVIDENCE/'Projected-Mosaic-Traces1920.png')
    json_write(EVIDENCE/'Projected-Mosaic-Geometry.json',pdata)
    # Whole-pixel enlargements are review output; never become production textures.
    sheet=Image.new('RGB',(1920,920),(16,21,32));sd=ImageDraw.Draw(sheet);sd.text((25,15),'Approved concept · original native structural surfaces',font=font(31,True),fill='white')
    sd.text((25,55),'64² worn slate faces / 192² masked stone inlay · physical meshes supply projection · original fire preserved',font=font(23),fill=(168,187,207))
    for x,label,im,zoom in [(35,'Paving64 · large worn blue slate',paving,7),(560,'StoneFaces64 · no painted brick courses',stone,7),(1090,'Mosaic192 · larger flat trident + laurels',mos,4)]:
        sd.text((x,109),label,font=font(21,True),fill=(205,219,234));sheet.paste(im.resize((im.width*zoom,im.height*zoom),Image.Resampling.NEAREST),(x,150))
    sd.text((35,633),'Native patterns are newly authored.',font=font(23),fill=(190,210,229));sd.text((35,668),'No generated image is repainted or reduced.',font=font(23),fill=(190,210,229))
    sd.text((35,721),'Native color swatches sampled read-only from the approved concept:',font=font(21),fill=(168,187,207))
    for i,(name,c) in enumerate(palette.items()):
        col=i%7;row=i//7;xx=35+col*146;yy=761+row*48;sd.rectangle((xx,yy,xx+45,yy+28),fill=c);sd.text((xx+52,yy+3),name.replace('floor_','F ').replace('stone_','S ').replace('inlay_','I '),font=font(12),fill=(175,194,214))
    sheet.save(EVIDENCE/'Native-Art-Contact-Sheet.png')
    fire_after={str(p):digest(p) for p in fire_paths};assert fire_after==fire_before,'Original fire bitmap changed during this authoring run'
    specs=dict(camera_pitch_degrees=-50,camera_yaw_degrees=-45,ground_axes_degrees=[-ANGLE,ANGLE],upright_axis_degrees=90,
               world_to_screen_rows=[[SQ,SQ,0],[-SQ*SIN,SQ*SIN,-COS]],
               geometry_guidance={'wall':'Axis-aligned massive slate mesh, restrained physical joints/courses; do not use an angled image as depth','column':'World-XY square/rectangular monolithic shaft; stacked stepped box pedestals/capitals and restrained vertical panels. Native cracks/chips are surface wear, without repeated painted brick courses.','stairs':'Real world-XY treads/rises, flush connected supporting landings; no perspective-painted stairs','fluting':'Optional shallow real Z-running panel geometry; curved/fluted contours are not orthogonal trace evidence'},
               current_camera_agent_column_ranges={'main_rear_width_depth_world':[70,105],'main_rear_height_world':[280,410],'short_foreground_width_depth_world':[45,80],'short_foreground_height_world':[140,245]},
               billboard_guide=str(gp),billboard_guide_sha256=digest(gp),mosaic_geometry=pdata)
    json_write(ART/'Native-Geometry-Specification.json',specs)
    report=dict(status='Native surface revision02 authored after actual FullArt02 review; runtime reimport/review pending',revision=2,revision_reason='Replace repeated small brick courses with massive worn slate; replace black micro-tesserae mosaic carpet with large blue paving and a separate inlay mask; enlarge organic motif and quiet border.',generator_path=str(Path(__file__).resolve()),generator_sha256=digest(Path(__file__)),seed=args.seed,provenance=provenance,palette_rgb={k:list(v) for k,v in palette.items()},textures=entries,
                fire_bitmap_hashes_before=fire_before,fire_bitmap_hashes_after=fire_after,original_fire_unchanged=True,mosaic_design=motif,
                material_suggestions={'common_texture_parameter':'AtlasTexture','paving_TileWorldSize':150.,'mosaic_side_world':args.mosaic_side,'mosaic_origin':'root runtime chooses shared mosaic world center','opaque_physical_mesh':True,'tint_default':[1,1,1,1],
                                      'face_shading':{'top':1.05,'positive_X':.78,'positive_Y':.56},'local_light':'Small bounded warm MPC contribution; avoid a global brightness/gold wash','mosaic_material_contract':'Sample actual surrounding worldXY paving with the same floor grading/local light where InlayMaskTexture.R=0; sample quieter mosaic art with inlay grading where mask=1. Never multiply the floor background by the quieter inlay emissive scale.','UV':'Physical mesh/world face coordinates; no view-plane pixel-quantization warp','pixel_fidelity':'nearest; no mipmaps; no bloom/antialiasing introduced by this script'},
                ground_texture_orientation='Top-down orthographic textures; perimeter orientation comes from a yaw0 worldXY square',
                            texture_density_note='2.34375 is the common billboard/paving baseline. Mosaic uses the camera-agent fixed398 world side and192 native texels, so its uniform physical UV pitch is recorded separately; no anisotropic stretch.',
                paving_regions=paving_regions,stone_regions=stone_regions,source_bitmap_modified=False,reference_game_pixels_used=False,
                review_output=str(EVIDENCE/'Native-Art-Contact-Sheet.png'))
    json_write(ART/'Native-Art-Manifest.json',report);json_write(EVIDENCE/'Authoring-Report.json',report)
    raster_max=max(t['native_transverse_residual_pixels'] for t in gdata['traces'])
    mosaic_raster_max=max(t['raster_transverse_residual_pixels'] for t in pdata['traces'])
    assert raster_max<=1 and mosaic_raster_max<=1,'Construction guide exceeded one-native-pixel raster endpoint residual'
    checks=dict(native_dimensions={e['name']:e['native_dimensions'] for e in entries},
                all_color_texture_pixels_opaque=all(im.mode=='RGB' for im in (paving,stone,mos)),mosaic_mask_values=sorted(set(pixels(mosmask))),mosaic_mask_native_dimensions=list(mosmask.size),mosaic_inlay_native_pixels=sum(v==255 for v in pixels(mosmask)),
                paving_wrap_edges_identical=(pixels(paving.crop((0,0,1,64)))==pixels(paving.crop((63,0,64,64))) and pixels(paving.crop((0,0,64,1)))==pixels(paving.crop((0,63,64,64)))),
                stone_wrap_edges_identical=(pixels(stone.crop((0,0,1,64)))==pixels(stone.crop((63,0,64,64))) and pixels(stone.crop((0,0,64,1)))==pixels(stone.crop((0,63,64,64)))),
                scaffold_max_native_endpoint_transverse_residual=raster_max,mosaic_guide_max_native_endpoint_transverse_residual=mosaic_raster_max,
                trident_projected_head_direction=project([SQ,-SQ,0]),
                fire_source_and_production_unchanged=fire_before==fire_after,reference_identity_matches_approved=True,
                validation_scope='Native authoring, physical UV orientation and offline analytic raster guides only; not an actual engine camera/render approval')
    json_write(EVIDENCE/'Validation-Checks.json',checks)
    print(json.dumps({'manifest':str(ART/'Native-Art-Manifest.json'),'contact_sheet':report['review_output'],'calibration_guide':str(gp),'native_dimensions':checks['native_dimensions'],'fire_unchanged':True},indent=2))

if __name__=='__main__':main()
