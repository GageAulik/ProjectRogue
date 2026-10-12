"""Original code-native 3D construction guides; never production sprite art.

Does not alter preparation/import scripts, input records or earlier guides.
Exact continuous camera projection and ground pivots are recorded separately
from rounded grayscale diagnostic pixels. No editor or image generator runs.
"""
from pathlib import Path
import json,math,argparse,hashlib
from PIL import Image,ImageDraw,ImageFont

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'ArtSource/LobbyRestart/DimensionalPass/Guides'
REVIEW=ROOT/'Saved/Validation/ApprovedConcept-20261009/DimensionalPass/PropGuides'
SQ=math.sqrt(.5);SIN=math.sin(math.radians(50));COS=math.cos(math.radians(50));DENSITY=2.34375
ANGLE=math.degrees(math.atan(SIN))
SIZES={'Library':(112,128),'Equipment':(144,128),'Merchant':(160,144),'Chest':(80,64),'Portal':(96,160),'Canopy':(168,192)}

def write(p,v):p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(v,indent=2)+'\n',encoding='utf-8')

class Scene:
    def __init__(self,name):self.name=name;self.components=[];self.front='WorldY +37.45372deg' if name!='Portal' else 'WorldX -37.45372deg'
    def box(self,name,c,s,role='rigid architectural/furniture scaffold'):
        a=[c[i]-s[i]/2 for i in range(3)];b=[c[i]+s[i]/2 for i in range(3)]
        x,y,z=a;X,Y,Z=b;v=[[x,y,z],[X,y,z],[X,Y,z],[x,Y,z],[x,y,Z],[X,y,Z],[X,Y,Z],[x,Y,Z]]
        self.components.append(dict(name=name,world_vertices=v,faces=[([0,3,7,4],177),([3,2,6,7],207),([4,5,6,7],233)],trace_edges=[('WorldX',7,6),('WorldY',4,7),('WorldZ',3,7)],role=role))
    def surface(self,name,vertices,faces,edges,role):self.components.append(dict(name=name,world_vertices=vertices,faces=faces,trace_edges=edges,role=role))

def library():
    s=Scene('Library')
    s.box('GroundPlinth',[0,0,5],[84,184,10]);s.box('DeepBack',[30,0,106],[8,172,192]);s.box('EndWallNear',[0,83,106],[72,8,192]);s.box('EndWallFar',[0,-83,106],[72,8,192])
    for level,z in enumerate([24,80,136],1):
        s.box(f'Shelf{level}',[-3,0,z],[78,172,8])
        for index,y in enumerate([-61,-34,-5,24,53]):
            h=[32,43,35,47,37][(index+level)%5]
            s.box(f'Shelf{level}BookCluster{index}',[-10,y,z+4+h/2],[27,17,h],'Box volume placeholder for organic books/goods; not a demand to box ornament')
    for y in [-84,84]:s.box('FrontUpright'+str(y),[-36,y,105],[8,8,190])
    s.box('CabinetTop',[0,0,205],[80,184,10])
    return s

def equipment():
    s=Scene('Equipment')
    s.box('GroundPlinth',[0,0,6],[84,242,12]);s.box('DeepCounter',[0,0,50],[76,224,76]);s.box('CounterTop',[-4,0,91],[86,238,10])
    for y in [-107,107]:s.box('RackUpright'+str(y),[25,y,116],[12,12,208])
    s.box('RackCrossRail',[25,0,213],[14,224,14])
    for i,y in enumerate([-74,-30,18,63]):s.box('HangingEquipmentVolume'+str(i),[17,y,155],[13,27,67],'Compact solid placeholder for hanging weapon/armor; decorative silhouette is illustrative')
    for i,y in enumerate([-72,13,66]):s.box('CounterShieldVolume'+str(i),[-31,y,112],[11,39,44],'Depth-bearing placeholder; actual shields may be curved')
    return s

def merchant():
    s=Scene('Merchant')
    s.box('GroundPlinth',[0,0,5],[178,206,10]);s.box('CounterBody',[-59,0,51],[48,190,82]);s.box('CounterTop',[-61,0,96],[56,206,8])
    for x in [-74,74]:
        for y in [-89,89]:s.box('CornerPost'+str((x,y)),[x,y,89],[10,10,158])
    s.box('FrontEaveBar',[-78,0,168],[12,198,10]);s.box('RearEaveBar',[78,0,168],[12,198,10]);s.box('RoofRidge',[0,0,210],[174,10,10])
    vertices=[[-84,-100,167],[84,-100,167],[-84,0,214],[84,0,214],[-84,100,167],[84,100,167]]
    s.surface('PitchedClothRoof',vertices,[([0,1,3,2],224),([2,3,5,4],239)],[('WorldX ridge',2,3),('WorldX left eave',0,1),('WorldX right eave',4,5)],'Pitched cloth plane construction. Ridge/eave length at equal elevation is a real ground-axis edge. Sloping gable width segments are not ground-axis edges.')
    s.box('SideCrateVolume',[43,62,32],[48,58,44],'Illustrative goods crate volume; retains compact booth depth')
    return s

def chest():
    s=Scene('Chest');s.box('Body',[0,0,29],[76,104,58]);s.box('ThickLid',[0,0,64],[82,110,12]);s.box('FrontLatch',[-40,0,39],[6,14,28])
    for y in [-36,36]:s.box('BackHinge'+str(y),[38,y,59],[8,14,15])
    for y in [-34,34]:s.box('LidBand'+str(y),[0,y,71],[82,8,3])
    return s

def portal():
    s=Scene('Portal');s.box('LowerBase',[0,0,8],[170,86,16]);s.box('RaisedSill',[0,0,22],[154,66,12])
    for x in [-62,62]:s.box('StoneUpright'+str(x),[x,0,185],[25,48,314])
    s.box('StoneHeader',[0,0,350],[152,56,16]);s.box('HeaderCap',[0,0,363],[164,66,10])
    # This genuinely open frame has no filled front plane. Generated spectral
    # glow/crystals remain organic and require no orthogonal contour claim.
    return s

def rejected_canopy01():
    s=Scene('Canopy')
    # Actual existing pillar centers relative to Dealer7. Their ground collision
    # footprints and all service/tour positions stay unchanged.
    left=(-136.825961,-78.858526);right=(154.884843,45.574848)
    s.box('LeftSupportColumn',[*left,145],[49,49,290])
    s.box('RightSupportColumn',[*right,165],[53.2,53.2,330])
    s.box('LeftSupportCap',[*left,294],[57.82,57.82,8])
    s.box('RightSupportCap',[*right,334],[62.776,62.776,8])
    for x,sx in [(-22,'-'),(22,'+')]:
        for y,sy in [(-15,'-'),(15,'+')]:s.box('TableLeg'+sx+sy,[x,y,34],[8,8,68])
    s.box('TableTop',[0,0,76],[80,64,12])
    # Non-box organic loft: these ties/boundaries are construction control
    # points, never a demand that cloth folds or ivy follow cuboid axes.
    dx,dy=right[0]-left[0],right[1]-left[1];length=math.hypot(dx,dy)
    offset=(-dy/length*60,dx/length*60);mid=((left[0]+right[0])/2,(left[1]+right[1])/2)
    def edge(p,sign,z):return [p[0]+sign*offset[0],p[1]+sign*offset[1],z]
    vertices=[edge(left,1,306),edge(mid,1,338),edge(right,1,346),
              [*left,298],[*mid,355],[*right,338],
              edge(left,-1,273),edge(mid,-1,268),edge(right,-1,313),
              edge(left,-1,233),edge(mid,-1,218),edge(right,-1,273)]
    faces=[([0,1,4,3],194),([1,2,5,4],204),([3,4,7,6],165),([4,5,8,7],179),
           ([6,7,10,9],143),([7,8,11,10],156)]
    s.surface('CanopyClothLoft',vertices,faces,[],
              'Organic sagging cloth loft with cap ties at vertices3/5; roof folds/flap/ivy are excluded from rigid box/orthogonal-edge certification')
    return s

def canopy():
    s=Scene('Canopy');s.front='WorldX -37.45372deg'
    for x,label in [(-110,'Left'),(110,'Right')]:
        s.box('Front'+label+'StoneBase',[x,-60,8],[48,48,16])
        s.box('Front'+label+'StoneShaft',[x,-60,139],[42,42,246])
        s.box('Front'+label+'StoneCap',[x,-60,266],[48,48,8])
        s.box('Rear'+label+'WoodPost',[x,-110,157.5],[12,12,315])
    s.box('FrontSupportRail',[0,-60,250],[184,10,8])
    s.box('RearSupportRail',[0,-110,309],[232,12,12])
    for x,sx in [(-75,'-'),(75,'+')]:
        for y,sy in [(-115,'-'),(-45,'+')]:s.box('TableLeg'+sx+sy,[x,y,45],[10,10,90])
    s.box('TableBody',[0,-80,62],[164,80,56])
    s.box('TableTop',[0,-80,96],[190,96,12])
    # Broad soft loft rises to the covered rear rail. The narrower front ties
    # are below/between the external caps rather than piercing their corners.
    vertices=[[-130,-150,310],[0,-152,306],[130,-150,310],
              [-130,-110,328],[0,-112,326],[130,-110,328],
              [-84,-60,258],[0,-60,256],[84,-60,258],
              [-84,-20,246],[0,-18,240],[84,-20,246]]
    faces=[([0,1,4,3],194),([1,2,5,4],201),([3,4,7,6],222),([4,5,8,7],229),
           ([6,7,10,9],207),([7,8,11,10],213)]
    s.surface('CanopyClothLoft',vertices,faces,[],
              'Organic broad sagging tarp, covered raised rear rail and inner-front-cap tie vertices6/8. Curved cloth contours are excluded from rigid orthogonal-edge checks.')
    s.surface('CanopyRearCurtain',[[-130,-150,310],[0,-152,306],[130,-150,310],[-130,-150,100],[0,-156,90],[130,-150,100]],
              [([0,1,4,3],91),([1,2,5,4],102)],[],
              'Organic deep rear curtain/recess; natural folds/ivy/damaged hem are excluded from rigid box checks')
    s.surface('CanopyFrontValance',[[-84,-20,246],[0,-18,240],[84,-20,246],[-84,-20,239],[0,-18,235],[84,-20,239]],
              [([0,1,4,3],155),([1,2,5,4],166)],[],
              'Organic short front overhang/valance; uneven hanging hem is not an orthogonal structural edge')
    # Exact endpoints for real attachment geometry. Small cord volumes remain
    # decorative/non-box; the builder must use these actual connecting points.
    cords=[([-86,-60,265],[-84,-60,258]),([86,-60,265],[84,-60,258]),
           ([-110,-110,315],[-110,-110,327.6923076923077]),([110,-110,315],[110,-110,327.6923076923077])]
    for i,(a,b) in enumerate(cords):
        vertices=[a,b,[b[0],b[1]+2,b[2]],[a[0],a[1]+2,a[2]]]
        s.surface('CanopyAttachmentCord'+str(i),vertices,[([0,1,2,3],62)],[],
                  'Decorative cloth attachment strip; endpoints must actually connect fabric and supports. Not an axis-box or organic contour certificate.')
    return s

BUILDERS={'Library':library,'Equipment':equipment,'Merchant':merchant,'Chest':chest,'Portal':portal,'Canopy':canopy}

def canopy_depth_raster(image,scene,project,world_fit):
    """Direct native pixel-center triangle depth; no high-res intermediate.

    Only the new Canopy guide uses this. The six approved guide rasters retain
    their original code path/bytes. Native diagnostic line width is one pixel.
    """
    width,height=image.size;pixels=image.load();depth=[[-math.inf]*width for _ in range(height)];owner=[[-1]*width for _ in range(height)];edges=[]
    toward=(-SQ*COS,SQ*COS,SIN)
    def distance(p):return sum(a*b for a,b in zip(p,toward))
    for component_index,component in enumerate(scene.components):
        vertices=[[v*world_fit for v in p] for p in component['world_vertices']]
        points=[project(p) for p in vertices];values=[distance(p) for p in vertices]
        for indices,gray in component['faces']:
            for a,b in zip(indices,indices[1:]+indices[:1]):edges.append((points[a],points[b],values[a],values[b],component_index))
            for j in range(1,len(indices)-1):
                ids=(indices[0],indices[j],indices[j+1]);a,b,c=[points[i] for i in ids];z=[values[i] for i in ids]
                denom=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
                if abs(denom)<1e-10:continue
                xmin=max(0,math.floor(min(a[0],b[0],c[0])));xmax=min(width-1,math.ceil(max(a[0],b[0],c[0])))
                ymin=max(0,math.floor(min(a[1],b[1],c[1])));ymax=min(height-1,math.ceil(max(a[1],b[1],c[1])))
                for y in range(ymin,ymax+1):
                    for x in range(xmin,xmax+1):
                        px,py=x+.5,y+.5
                        u=((b[1]-c[1])*(px-c[0])+(c[0]-b[0])*(py-c[1]))/denom
                        v=((c[1]-a[1])*(px-c[0])+(a[0]-c[0])*(py-c[1]))/denom;w=1-u-v
                        if min(u,v,w)<-1e-9:continue
                        d=u*z[0]+v*z[1]+w*z[2]
                        if d>depth[y][x]:depth[y][x]=d;owner[y][x]=component_index;pixels[x,y]=(gray,)*3
    for a,b,za,zb,component_index in edges:
        dx,dy=b[0]-a[0],b[1]-a[1];length2=dx*dx+dy*dy
        if length2<1e-9:continue
        xmin=max(0,math.floor(min(a[0],b[0])-.6));xmax=min(width-1,math.ceil(max(a[0],b[0])+.6))
        ymin=max(0,math.floor(min(a[1],b[1])-.6));ymax=min(height-1,math.ceil(max(a[1],b[1])+.6))
        for y in range(ymin,ymax+1):
            for x in range(xmin,xmax+1):
                t=max(0,min(1,((x+.5-a[0])*dx+(y+.5-a[1])*dy)/length2))
                if math.hypot(x+.5-a[0]-t*dx,y+.5-a[1]-t*dy)>.55:continue
                # A covered rear rail must not leak a diagnostic wire through
                # the cloth due to a pixel-center vs edge sampling allowance.
                if owner[y][x] not in (-1,component_index):continue
                if za+t*(zb-za)>=depth[y][x]-DENSITY*.6:pixels[x,y]=(58,)*3

def render(scene,destination=None):
    width,height=SIZES[scene.name];gutter=4
    def relative(p):x,y,z=p;return [SQ*(x+y)/DENSITY,-(SQ*SIN*(x-y)+COS*z)/DENSITY]
    points=[relative(p) for c in scene.components for p in c['world_vertices']];lo=[min(p[i] for p in points) for i in range(2)];hi=[max(p[i] for p in points) for i in range(2)]
    # When a provisional physical model exceeds its native diagnostic canvas,
    # shrink all WORLD coordinates uniformly. Density and projection remain
    # exact; the recorded model scale is not a sprite/native output resize.
    world_fit=min(1,(width-2*gutter)/(hi[0]-lo[0]),(height-2*gutter)/(hi[1]-lo[1]));lo=[v*world_fit for v in lo];hi=[v*world_fit for v in hi]
    pivot=[(width-(hi[0]-lo[0]))/2-lo[0],(height-(hi[1]-lo[1]))/2-lo[1]]
    def project(p):q=relative(p);return [pivot[i]+q[i] for i in range(2)]
    image=Image.new('RGB',(width,height),'white');draw=ImageDraw.Draw(image)
    for x in range(0,width,4):draw.line((x,0,x,height-1),fill=(244,244,244))
    for y in range(0,height,4):draw.line((0,y,width-1,y),fill=(244,244,244))
    traces=[];records=[]
    for component in scene.components:
        vertices=[[v*world_fit for v in p] for p in component['world_vertices']];native=[project(p) for p in vertices];raster=[[round(v) for v in p] for p in native]
        if scene.name!='Canopy':
            for indices,gray in component['faces']:draw.polygon([tuple(raster[i]) for i in indices],fill=(gray,)*3,outline=(58,)*3)
        for role,a,b in component['trace_edges']:
            p,q=native[a],native[b];ra,rb=raster[a],raster[b];angle=math.degrees(math.atan2(q[1]-p[1],q[0]-p[0]));rounded=math.degrees(math.atan2(rb[1]-ra[1],rb[0]-ra[0]));length=math.dist(ra,rb);res=abs(math.sin(math.radians(rounded-angle))*length)
            traces.append(dict(component=component['name'],axis=role,world_start=vertices[a],world_end=vertices[b],native_start=p,native_end=q,raster_start=ra,raster_end=rb,analytic_angle_degrees=angle,raster_angle_degrees=rounded,raster_native_segment_length=length,raster_transverse_endpoint_residual_pixels=res,raster_scope='Short native diagnostic edge: cannot establish a generated-art angle pass' if length<12 else 'Mathematical diagnostic edge only; generated output needs separate traces'))
        if scene.name!='Canopy' and component['name'] in ['GroundPlinth','LowerBase','ThickLid','CabinetTop','CounterTop','StoneHeader','RoofRidge']:
            for point in raster[-4:]:x,y=point;draw.ellipse((x-1,y-1,x+1,y+1),fill='black')
        records.append({'name':component['name'],'role':component['role'],'world_vertices':vertices,'native_projected_vertices':native,'raster_vertices':raster,'faces':[ids for ids,gray in component['faces']]})
    if scene.name=='Canopy':canopy_depth_raster(image,scene,project,world_fit)
    x,y=pivot;draw.ellipse((x-3,y-3,x+3,y+3),fill='white',outline='black');draw.line((x-5,y,x+5,y),fill='black');draw.line((x,y-5,x,y+5),fill='black')
    target=destination or OUT;target.mkdir(parents=True,exist_ok=True);path=target/f'{scene.name}-Projection{width}x{height}.png';image.save(path)
    record=dict(name=scene.name,role='CONSTRUCTION DIAGNOSTIC ONLY; never import as sprite artwork',native_canvas=[width,height],opaque_white_background=True,grayscale_only=True,camera_pitch=-50,camera_yaw=-45,ground_axes_degrees=[-ANGLE,ANGLE],front_long_axis=scene.front,upright_axis_degrees=90,shared_world_units_per_native_pixel=DENSITY,projection_pixels_per_world_unit=1/DENSITY,world_to_screen_rows=[[SQ,SQ,0],[-SQ*SIN,SQ*SIN,-COS]],provisional_geometry_uniform_world_fit=world_fit,ground_center_world=[0,0,0],ground_center_native=pivot,ground_center_uv=[pivot[0]/width,pivot[1]/height],ground_center_note='Construction crosshair is the true worldground center; actual generated source needs its own measured pivot.',components=records,traces=traces,full_scaffold_native_bounds=[lo[0]+pivot[0],lo[1]+pivot[1],hi[0]+pivot[0],hi[1]+pivot[1]],maximum_independently_rounded_endpoint_residual_native_pixels=max(t['raster_transverse_endpoint_residual_pixels'] for t in traces),raster_uncertainty_note='Native corners rounded independently; short edges may deviate by up tosqrt(2) transverse pixels between their rounded endpoints. Exact continuous coordinates are preserved. This guide supplies no output-source/native pass.',guide_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),acceptance_limit='Input geometry and compact volumes only. No generated-art perspective/style match, footprint commitment or gameplay acceptance implied.')
    if destination:record.update(status='CANDIDATE_REVIEW_REQUIRED',selected_for_production=False,review_note='Revised covered-stall foundation only. User/root review is required before replacing rejected ArtSource guide or changing native consumer metadata.')
    elif scene.name=='Canopy':record.update(status='SELECTED_CONSTRUCTION_CAPTURE_PENDING',construction_selected=True,selected_for_production=False,review_note='Root selected exact Guide03 construction for implementation/capture. Finished colored-art, actual runtime/import and user visual acceptance remain separate.')
    if scene.name=='Canopy':record['diagnostic_visibility_method']='Direct native pixel-center triangle depth from actual toward-camera(-cos50/sqrt2,+cos50/sqrt2,sin50); one-pixel wire edges are gated to their own visible component/background and use0.6-native-texel depth allowance. Covered components cannot leak diagnostic edges through cloth. No image/source-art edits or high-resolution reduction.'
    write(path.with_suffix('.json'),record);review=destination or REVIEW;review.mkdir(parents=True,exist_ok=True);image.resize((width*6,height*6),Image.Resampling.NEAREST).save(review/f'{scene.name}-Guide-Review.png')
    return path,record

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--only',nargs='*',choices=list(SIZES));parser.add_argument('--candidate-only',action='store_true');args=parser.parse_args();rows=[]
    for name in args.only or SIZES:
        if name=='Canopy' and not args.candidate_only:
            contract=OUT.parent/'Canopy-Integration-Contract.json'
            if contract.exists() and json.loads(contract.read_text()).get('status')=='REJECTED_BY_USER':parser.error('Current Canopy guide was rejected; use --only Canopy --candidate-only for a Saved review preview')
        destination=ROOT/'Saved/Validation/DimensionalPass-20261009/CanopyPipeline/Review-Guide03' if args.candidate_only else None
        path,record=render(BUILDERS[name](),destination);rows.append(dict(name=name,path=str(path),record=str(path.with_suffix('.json')),ground_center_native=record['ground_center_native'],world_fit=record['provisional_geometry_uniform_world_fit']))
    indexdir=destination or REVIEW
    write(indexdir/('Canopy-Guide-Index.json' if [r['name'] for r in rows]==['Canopy'] else 'Guide-Family-Index.json'),rows)
    if len(rows)==5:
        sheet=Image.new('RGB',(1920,1040),(22,26,34));d=ImageDraw.Draw(sheet);f=ImageFont.truetype(r'C:\Windows\Fonts\arial.ttf',22);bold=ImageFont.truetype(r'C:\Windows\Fonts\arialbd.ttf',30)
        d.text((24,16),'Dimensional prop construction guides',font=bold,fill='white');d.text((24,56),'Original camera −50°/−45° · exact continuous axes±37.45372° · source/output approval remains separate',font=f,fill=(184,202,216))
        for i,row in enumerate(rows):
            x=20+(i%3)*632;y=98+(i//3)*465;im=Image.open(row['path']);zoom=max(1,min(570//im.width,345//im.height));v=im.resize((im.width*zoom,im.height*zoom),Image.Resampling.NEAREST)
            d.text((x+16,y+4),row['name'],font=bold,fill='white');sheet.paste(v,(x+(608-v.width)//2,y+50));px,py=row['ground_center_native'];d.text((x+16,y+412),f'Construction foot({px:.2f},{py:.2f}) · native{im.width}×{im.height}',font=f,fill=(184,202,216))
        d.text((1298,614),'Guide only. No sprite imported.',font=bold,fill='white');d.text((1298,661),'Ground crosshair is not alpha bottom.',font=f,fill=(184,202,216));d.text((1298,700),'Organic shapes remain organic.',font=f,fill=(184,202,216));d.text((1298,739),'Pitched roof slopes are not ground rays.',font=f,fill=(184,202,216))
        sheet.save(REVIEW/'Guide-Family-Contact-Sheet.png')
    print(json.dumps(rows,indent=2))

if __name__=='__main__':main()
