"""Reproduce the reference-traced layout, exact world-XY bounds and route checks."""
import base64, functools, heapq, json, math, pathlib, re, struct
ROOT=pathlib.Path(__file__).resolve().parents[4]
OUT=pathlib.Path(__file__).parent
HEADER=ROOT/'Source/ProjectRogue/RogueLobbyLayout.h'
REFERENCE=OUT.parent/'Reference.png'
K=.7660444431
SCALE=2.2
f32=lambda x:struct.unpack('f',struct.pack('f',x))[0]
pair=lambda p:tuple(f32(x) for x in p)
add=lambda a,b:(a[0]+b[0],a[1]+b[1])
sub=lambda a,b:(a[0]-b[0],a[1]-b[1])
norm=lambda a:math.hypot(*a)
world=lambda p:((p[0]-p[1])/math.sqrt(2),(p[0]+p[1])/math.sqrt(2))
plan=lambda p:((p[0]+p[1])/math.sqrt(2),(-p[0]+p[1])/math.sqrt(2))
trace=lambda p:pair(((p[0]-790)*SCALE,(p[1]-500)*SCALE/K))
image=lambda p:(790+p[0]/SCALE,500+p[1]*K/SCALE)
names=['DescentGate','Armory','TalentShrine','Memorial','Forge','DifficultyLight','BlessingAltar','Dealer','Quests']
roles=['Portal','Chest','Equipment','Campfire','Merchant','Difficulty','Library','Canopy','Monument']
feet=[(95,614),(1310,565),(1245,280),(811,756),(1187,530),(345,577),(1413,592),(689,315),(240,350)]
offsets=[(170,10),(-134,213),(-60,240),(130,0),(-100,250),(170,0),(-141,146),(0,180),(100,310)]
family_fit={0:124/104,1:62/80,4:140/176,6:70/96,7:214/264}
offsets=[tuple(v*family_fit.get(i,1) for v in offset) for i,offset in enumerate(offsets)]
radii=[35,30,44,36,48,30,38,0,66]
stations=[dict(id=n,role=roles[i],reference_foot=feet[i],foot=trace(feet[i]),approach=pair(add(trace(feet[i]),offsets[i])),blocker_radius=radii[i]) for i,n in enumerate(names)]
# Broad single sanctuary apron; tracing includes rear plinths and both front exits.
# Organic perimeter irregularities are independent of the strict XY stone grid.
floor=[trace(p) for p in [(15,315),(230,225),(403,226),(495,207),(740,170),(740,112),(834,112),(834,155),(994,178),(1180,161),(1382,279),(1466,410),(1495,635),(1320,698),(1058,824),(989,875),(766,892),(626,843),(512,810),(452,849),(380,832),(277,757),(181,713),(25,672),(8,590),(15,445)]]
arrival=trace((499,590));entrance=trace((917,803));entrancefoot=trace((940,837));overview=trace((750,474))
stairs=[]
for name,center,out,width in [('Southeast',entrancefoot,(0,1,0),360),('Southwest',(-823,920),(-1,0,0),240)]:
    tangent=(1,-1) if name=='Southeast' else (1,1)
    delta=tuple(v*width*.5/math.sqrt(2) for v in tangent)
    stairs.append(dict(id=name,threshold=pair(center),outward=out,width=width,steps=5,run=28,rise=14,boundary_start=pair(add(center,delta)),boundary_end=pair(sub(center,delta))))
# Replace the old buried thresholds with two exact finite-floor boundary edges.
floor[15:16]=[stairs[0]['boundary_start'],stairs[0]['boundary_end']]
floor[20:22]=[stairs[1]['boundary_start'],stairs[1]['boundary_end']]
# Hidden rear support for the measured long Monument02 lower plinth.
floor[2:2]=[trace((285,197)),trace((325,197))]
columns=[]
canopy_calibration=next(a for a in json.loads((OUT.parent/'Sprite-Calibration.json').read_text())['assets'] if a['family']=='Canopy')
canopy_landmarks=canopy_calibration['ground_landmarks']
for name,landmark,w,h in [('CanopyLeft','left_stone_foot',104,486),('CanopyRight','right_stone_foot',104,486),('CanopyRearLeft','rear_wood_mast_foot',30,567)]:
    offset=tuple(v*214/canopy_calibration['logical_canvas'][0] for v in canopy_landmarks[landmark]['planar_offset_world'])
    w*=family_fit[7];h*=family_fit[7]
    columns.append(dict(id=name,foot=pair(add(stations[7]['foot'],offset)),width=w,depth=w,height=h,foreground=False))
# Every added column terminates a real rear/side wall, rather than standing in a path.
for name,p,w,h,front in [('RearWest',(432,281),96,540,False),('RearEast',(968,253),96,540,False),('EastCorner',(1388,421),94,450,False),('WestPortal',(44,389),74,320,False),('SouthwestButtress',(278,708),70,170,True),('SoutheastButtress',(1054,776),70,160,True)]:
    columns.append(dict(id=name,foot=trace(p),width=w,depth=w,height=h,foreground=front))
# The wall runs are exact world axes: plan DX = +/- DY. Their ends meet columns.
walls=[]
def wall(a,b,t=42,h=180,front=False):walls.append(dict(start=pair(a),end=pair(b),thickness=t,base_z=0,height=h,foreground=front))
wall((-1500,-520),(-1230,-790),48,250)
by_column={c['id']:c for c in columns}
rear_west=by_column['RearWest']['foot'];rear_east=by_column['RearEast']['foot'];east_corner=by_column['EastCorner']['foot'];west_portal=by_column['WestPortal']['foot']
wall(add(rear_west,(-300,-300)),rear_west,48,250)
wall(rear_west,add(rear_west,(220,-220)),48,250)
wall(add(rear_east,(-250,-250)),rear_east,48,250)
wall(rear_east,add(rear_east,(250,-250)),48,250)
# The rack occupies world X 1053..1253 and Y -72..567. Keep the actual
# masonry behind that installation, then return around its far end into the
# existing EastCorner. A front wall at X1061 previously hid the whole bench.
equipment_rear_x=1325
equipment_wall_start=add(rear_east,(250,-250))
equipment_rear_start=pair(plan((equipment_rear_x,world(equipment_wall_start)[1])))
equipment_rear_end=pair(plan((equipment_rear_x,world(east_corner)[1])))
wall(equipment_wall_start,equipment_rear_start,48,220)
wall(equipment_rear_start,equipment_rear_end,48,220)
wall(equipment_rear_end,east_corner,46,210)
# Only hidden rear/east support grows: 48 WU outside each corner leaves the
# 35-WU footing supported, without moving any station or enlarging the court.
floor[11:13]=[pair(plan((equipment_rear_x+48,world(equipment_wall_start)[1]-48))),pair(plan((equipment_rear_x+48,world(east_corner)[1]+48)))]
wall(east_corner,add(east_corner,(140,140)),46,210)
wall(west_portal,add(west_portal,(170,170)),42,150)
wall(by_column['SouthwestButtress']['foot'],add(by_column['SouthwestButtress']['foot'],(180,180)),40,100,True)
wall(by_column['SoutheastButtress']['foot'],add(by_column['SoutheastButtress']['foot'],(180,-180)),40,100,True)
def calibrate_canopy_offset(offset_world):
    x,y=plan(offset_world);a=canopy_calibration['forward_affine']
    return pair(world((x,a['k']*x/K+a['s']*y)))
furniture=[(0,'PortalLowerBase',(128,66),(0,0)),(1,'ChestBodyAndLatch',(58,68),(0,0)),(2,'EquipmentPlinthAndCounterOverhang',(70,300),(0,0)),(4,'MerchantGroundPlinth',(144,164),(0,0)),(6,'LibraryGroundPlinth',(66,128),(0,0)),(8,'MonumentLowerPlinth',(340*200/224,107*200/224),(63*200/224,-94*200/224)),(7,'CanopyTableBodyAndTop',(160,65),calibrate_canopy_offset((110,-133))),(7,'CanopyLeftCrate',(40,40),calibrate_canopy_offset((-91,-184))),(7,'CanopyRightCrate',(43,48),calibrate_canopy_offset((308,-51)))]
furniture=[(i,name,tuple(v*family_fit.get(i,1) for v in half),tuple(v*family_fit.get(i,1) for v in offset)) for i,name,half,offset in furniture]
# Equipment02 visible support feet extend beyond the bench body's rectangle.
# Separate measured bases retain the clear gaps instead of filling their AABB.
furniture.extend([(2,'EquipmentLeftReturnPost',(29,30),(-73,-303)),(2,'EquipmentRightPost',(30,30),(68,276))])
def segmentdist(p,a,b):
    d=sub(b,a);l=d[0]*d[0]+d[1]*d[1]
    t=max(0,min(1,((p[0]-a[0])*d[0]+(p[1]-a[1])*d[1])/l)) if l else 0
    return norm(sub(p,(a[0]+t*d[0],a[1]+t*d[1])))
def inside(p):
    result=False
    for a,b in zip(floor,floor[1:]+floor[:1]):
        if (a[1]>p[1])!=(b[1]>p[1]) and p[0]<(b[0]-a[0])*(p[1]-a[1])/(b[1]-a[1])+a[0]:result=not result
    return result
def rectclear(p,c,h,r):
    q=sub(world(p),c);dx=max(0,abs(q[0])-h[0]);dy=max(0,abs(q[1])-h[1])
    return math.hypot(dx,dy)>=r-.01 and (dx>0 or dy>0)
def clear(p,r=24):
    if not inside(p) or any(segmentdist(p,a,b)<r-.01 for a,b in zip(floor,floor[1:]+floor[:1])):return False
    for s in stations:
        if s['blocker_radius'] and norm(sub(p,s['foot']))<r+s['blocker_radius']-.01:return False
    for c in columns:
        if not rectclear(p,world(c['foot']),(c['width']*.59,c['depth']*.59),r):return False
        if inside(c['foot']) and norm(sub(p,c['foot']))<r+max(c['width'],c['depth'])*.55-.01:return False
    for i,_,h,o in furniture:
        if not rectclear(p,add(world(stations[i]['foot']),o),h,r):return False
    for w in walls:
        a,b=world(w['start']),world(w['end']);d=sub(b,a);ax=abs(d[0])>=abs(d[1]);along=max(abs(d[0]),abs(d[1]))*.5+2;across=w['thickness']*.5+11
        if not rectclear(p,((a[0]+b[0])/2,(a[1]+b[1])/2),(along,across) if ax else (across,along),r):return False
    return True
def lineclear(a,b,r=50):
    steps=max(1,math.ceil(math.dist(a,b)/6))
    return all(clear((a[0]+(b[0]-a[0])*i/steps,a[1]+(b[1]-a[1])*i/steps),r) for i in range(steps+1))
STEP=40
pnt=lambda q:(q[0]*STEP,q[1]*STEP)
@functools.lru_cache(None)
def edgeclear(a,b):return lineclear(pnt(a),pnt(b))
def octilinear(a,b):
    dx,dy=sub(b,a);return abs(dx)<.01 or abs(dy)<.01 or abs(abs(dx)-abs(dy))<.01
def path(a,b):
    assert clear(a,50),('start lacks routing margin',a)
    assert clear(b,50),('end lacks routing margin',b)
    if octilinear(a,b) and lineclear(a,b):return [a,b]
    def near(p):
        v=(round(p[0]/STEP),round(p[1]/STEP))
        return min((q for q in [(v[0]+x,v[1]+y) for x in range(-3,4) for y in range(-3,4)] if lineclear(p,pnt(q))),key=lambda q:math.dist(p,pnt(q)))
    start,end=near(a),near(b);front=[(0,start)];came={};cost={start:0};done=set()
    while front:
        _,cur=heapq.heappop(front)
        if cur in done:continue
        done.add(cur)
        if cur==end:break
        for x,y in [(-1,-1),(0,-1),(1,-1),(-1,0),(1,0),(-1,1),(0,1),(1,1)]:
            nxt=(cur[0]+x,cur[1]+y);nc=cost[cur]+math.hypot(x,y)
            if nc>=cost.get(nxt,1e30) or not edgeclear(cur,nxt):continue
            cost[nxt]=nc;came[nxt]=cur;heapq.heappush(front,(nc+math.dist(nxt,end),nxt))
    else:raise ValueError(('No route',a,b))
    route=[end]
    while route[-1]!=start:route.append(came[route[-1]])
    route=[a]+[pnt(q) for q in reversed(route)]+[b];simple=[a];i=0
    while i<len(route)-1:
        j=len(route)-1
        while j>i+1 and (not octilinear(route[i],route[j]) or not lineclear(route[i],route[j])):j-=1
        if math.dist(simple[-1],route[j])>.001:simple.append(pair(route[j]))
        i=j
    return simple
def build():
    # All three new alcove courses are supported and clear of every traced
    # rack base; this checks physical masonry instead of sprite depth order.
    for w in walls[5:8]:
        a,b=world(w['start']),world(w['end']);ax=abs(b[0]-a[0])>=abs(b[1]-a[1]);along=max(abs(b[0]-a[0]),abs(b[1]-a[1]))*.5+2;across=w['thickness']*.5+11
        center=((a[0]+b[0])/2,(a[1]+b[1])/2);half=(along,across) if ax else (across,along)
        for x,y in [(-1,-1),(-1,1),(1,-1),(1,1)]:assert inside(plan(add(center,(x*half[0],y*half[1])))),('unsupported equipment alcove wall',w)
        for i,name,h,o in furniture:
            if i==2:
                c=add(world(stations[i]['foot']),o)
                assert abs(c[0]-center[0])>h[0]+half[0] or abs(c[1]-center[1])>h[1]+half[1],('equipment wall intersects base',name,w)
    for stair in stairs:
        assert sum(math.dist(a,stair['boundary_start'])<.01 and math.dist(b,stair['boundary_end'])<.01 for a,b in zip(floor,floor[1:]+floor[:1]))==1,('missing stair boundary',stair['id'])
        at=world(stair['threshold']);out=stair['outward']
        inward=plan((at[0]-out[0]*40,at[1]-out[1]*40))
        assert clear(inward,24),('blocked stair apron',stair['id'])
        for step in range(stair['steps']):
            distance=stair['run']*(step+.5)
            assert not inside(plan((at[0]+out[0]*distance,at[1]+out[1]*distance))),('buried stair tread',stair['id'],step)
    for c in columns:
        for x,y in [(-1,-1),(-1,1),(1,-1),(1,1)]:assert inside(plan(add(world(c['foot']),(x*c['width']*.59,y*c['depth']*.59)))),('unsupported column base',c['id'])
    for i,name,h,o in furniture:
        for x,y in [(-1,-1),(-1,1),(1,-1),(1,1)]:assert inside(plan(add(add(world(stations[i]['foot']),o),(x*h[0],y*h[1])))),('unsupported furniture base',name)
    routes=[path(arrival,s['approach']) for s in stations]
    entrance_route=path(arrival,entrance)
    mosaic=[arrival,(-440,0),(0,-440),(440,0),(0,440),(-440,0),arrival]
    fire=stations[3]['foot'];fireloop=[pair(add(fire,(125*math.cos(t*math.pi/4),125*math.sin(t*math.pi/4)))) for t in range(9)]
    fireroute=path(arrival,fireloop[0])
    for route in routes+[mosaic,entrance_route,fireloop,fireroute]:
        for a,b in zip(route,route[1:]):assert lineclear(a,b,24),('blocked segment',a,b)
    focus=min((math.dist(a['approach'],b['approach']),a['id'],b['id']) for i,a in enumerate(stations) for b in stations[i+1:])
    assert focus[0]>208,('retained-focus overlap',focus)
    tour=[]
    for i in [8,7,6,2,4,1,5,0,3]:tour+=routes[i]+routes[i][-2::-1]
    tour+=mosaic+[(0,0),(176,-110),(0,0),arrival]+fireroute+fireloop+[stations[3]['approach']]+fireroute[::-1]+entrance_route
    checks=[]
    for start in [arrival]+[add(arrival,p) for p in [(12,0),(-12,0),(0,12),(0,-12)]]:
        at=start;frames=0
        for index,b in enumerate(tour):
            for _ in range(1200):
                dx,dy=sub(b,at)
                if math.hypot(dx,dy)<=18:break
                x=1 if dx>8 else -1 if dx<-8 else 0;y=1 if dy>8 else -1 if dy<-8 else 0;l=math.hypot(x,y)
                assert l,('keyboard deadlock',index,at,b)
                nxt=(at[0]+x/l*18.9,at[1]+y/l*18.9)
                assert lineclear(at,nxt,24),('keyboard collision',index,at,nxt,b)
                at=nxt;frames+=1
            else:raise AssertionError(('keyboard did not converge',index))
        checks.append(dict(start=start,frames=frames,targets=len(tour),passed=True))
    fmt=lambda n:f'{n:.8f}f';vec=lambda p:'{'+','.join(fmt(v) for v in p)+'}';tw=lambda p:'ToWorld('+vec(p)+')'
    old=HEADER.read_text();tail=old[old.index('inline double SegmentDistanceSquared'):];arch=old[old.index('inline bool IsArchitectureClear'):old.index('inline TConstArrayView<FVector> MosaicCorners')]
    arch=arch.replace('thickness+8','thickness+22').replace('Wall.Thickness*.5+4.','Wall.Thickness*.5+11.')
    s=old[:old.index('inline constexpr float WorldUnitsPerNativePixel')].replace('Mirrored red cavern: guide layout at source-native scale','Compact arcade sanctuary: reference-traced composition')
    s+='''inline constexpr float WorldUnitsPerNativePixel=3.f;
inline constexpr float CameraWidth=1500.f;
inline constexpr float OverviewCameraWidth=3650.f;
inline constexpr float CameraAspect=16.f/9.f;
inline constexpr float GroundScreenScale=.7660444431f;
inline constexpr float ConceptWidth=1500.f;
inline constexpr float ConceptHeight=855.f;
inline constexpr float WorldUnitsPerConceptPixel=2.2f;
inline constexpr float MosaicSide=880.f;
inline constexpr float CourtHalfExtent=MosaicSide*.5f;
inline constexpr float CourtRadius=CourtHalfExtent; // Compatibility only: the inlay is a square.
inline constexpr float MerchantHalfWidth=66.f;
inline FVector2D ConceptToPlan(float X,float Y)
{return {(X-790.f)*WorldUnitsPerConceptPixel,(Y-500.f)*WorldUnitsPerConceptPixel/GroundScreenScale};}
'''
    s+=old[old.index('// Historical unmirrored conversion'):old.index('    // Stable')]
    s+='    // Stable service identities occupy their accepted reference locations.\n    static const FStation Values[]={\n'
    s+=''.join('        {TEXT("'+q['id']+'"),'+vec(q['foot'])+','+vec(q['approach'])+','+fmt(q['blocker_radius'])+'},\n' for q in stations)+'    };return Values;\n}\n'
    s+=old[old.index('inline constexpr int32 StationCount'):old.index('inline FVector Arrival')]
    for name,p in [('Arrival',arrival),('OverviewCenter',overview),('EntranceApproach',entrance),('EntranceFoot',entrancefoot)]:s+='inline FVector '+name+'(){return '+tw(p)+';}\n'
    s+='''struct FEntranceStair
{const TCHAR* Id;FVector2D Threshold,BoundaryStart,BoundaryEnd;FVector Outward;float Width,Run,Rise;int32 Steps;};
inline TConstArrayView<FEntranceStair> EntranceStairs()
{
    // Thresholds are real boundary openings, not hidden below the floor apron.
    static const FEntranceStair Values[]={
'''
    s+=''.join('        {TEXT("'+q['id']+'"),'+vec(q['threshold'])+','+vec(q['boundary_start'])+','+vec(q['boundary_end'])+','+vec(q['outward'])+','+','.join(fmt(q[k]) for k in ['width','run','rise'])+','+str(q['steps'])+'},\n' for q in stairs)+'    };return MakeArrayView(Values);\n}\n'
    s+='''inline bool IsEntranceStairEdge(const FVector2D& A,const FVector2D& B)
{
    for(const auto& Stair:EntranceStairs())
        if((A.Equals(Stair.BoundaryStart,.1)&&B.Equals(Stair.BoundaryEnd,.1))||
            (B.Equals(Stair.BoundaryStart,.1)&&A.Equals(Stair.BoundaryEnd,.1)))return true;
    return false;
}
'''
    s+=old[old.index('inline FVector DepartureActivation'):old.index('inline TConstArrayView<FVector2D> FloorOutline')]
    s+='inline TConstArrayView<FVector2D> FloorOutline()\n{\n    static const FVector2D Values[]={\n'+''.join('        '+vec(p)+',\n' for p in floor)+'    };return MakeArrayView(Values);\n}\n'
    s+='struct FColumn {const TCHAR* Id;FVector2D Foot;float Width,Depth,Height;bool bForeground;};\ninline TConstArrayView<FColumn> Columns()\n{\n    static const FColumn Values[]={\n'
    s+=''.join('        {TEXT("'+c['id']+'"),'+vec(c['foot'])+','+','.join(fmt(c[k]) for k in ['width','depth','height'])+','+str(c['foreground']).lower()+'},\n' for c in columns)+'    };return MakeArrayView(Values);\n}\n'
    s+='struct FWallSection {FVector2D Start,End;float Thickness,BaseZ,Height;bool bForeground;};\ninline TConstArrayView<FWallSection> WallSections()\n{\n    // Exact world-X/Y retaining courses; independent cave silhouettes remain organic.\n    static const FWallSection Values[]={\n'
    s+=''.join('        {'+vec(w['start'])+','+vec(w['end'])+','+','.join(fmt(w[k]) for k in ['thickness','base_z','height'])+','+str(w['foreground']).lower()+'},\n' for w in walls)+'    };return MakeArrayView(Values);\n}\n'
    s+='struct FFurnitureFootprint {int32 Station;const TCHAR* Id;FVector2D HalfExtent;FVector2D CenterOffset=FVector2D::ZeroVector;};\ninline TConstArrayView<FFurnitureFootprint> FurnitureFootprints()\n{\n    static const FFurnitureFootprint Values[]={\n'
    s+=''.join('        {'+str(i)+',TEXT("'+n+'"),'+vec(h)+','+vec(o)+'},\n' for i,n,h,o in furniture)+'    };return MakeArrayView(Values);\n}\n'+arch
    s+='''inline TConstArrayView<FVector> MosaicCorners()
{
    // Real world-XY square; never a screen-space diamond stretched onto the floor.
    static const FVector Values[]={{-CourtHalfExtent,-CourtHalfExtent,0},{CourtHalfExtent,-CourtHalfExtent,0},{CourtHalfExtent,CourtHalfExtent,0},{-CourtHalfExtent,CourtHalfExtent,0}};
    return MakeArrayView(Values);
}
inline TConstArrayView<FVector> ServiceRoute(int32 Index)
{
    // Verified octilinear keyboard paths:283.5 WU/s,15fps,8WU key deadband,
    // 18WU arrival tolerance,24WU hero radius and50WU planning clearance.
'''
    for i,r in enumerate(routes):s+='    static const FVector Route'+str(i)+'[]={'+','.join(tw(p) for p in r)+'};\n'
    s+='    switch(FMath::Clamp(Index,0,StationCount-1)){\n'+''.join('        case '+str(i)+':return MakeArrayView(Route'+str(i)+');\n' for i in range(9))+'    }return MakeArrayView(Route0);\n}\n'
    for name,r in [('MosaicCirculation',mosaic),('EntranceRoute',entrance_route),('FireCirculation',fireloop),('FireApproachRoute',fireroute)]:s+='inline TConstArrayView<FVector> '+name+'()\n{\n    static const FVector Values[]={'+','.join(tw(p) for p in r)+'};\n    return MakeArrayView(Values);\n}\n'
    HEADER.write_text(s+tail)
    manifest=dict(reference=str(REFERENCE),reference_size=[1500,855],camera=dict(pitch=-50,yaw=-45,gameplay_width=1500,aspect=16/9,overview_width=3650),world_units_per_reference_pixel=SCALE,world_units_per_native_pixel=3,reference_origin=[790,500],ground_axis_degrees=math.degrees(math.atan(K)),mosaic=dict(shape='world_xy_square',side=880,corners_world=[[-440,-440],[440,-440],[440,440],[-440,440]]),stations=stations,floor_outline=floor,columns=columns,walls=walls,furniture=[dict(station=i,id=n,half_extent_world=h,center_offset_world=o) for i,n,h,o in furniture],arrival=arrival,entrance=entrance,entrance_foot=entrancefoot,overview_center=overview,service_routes=routes,mosaic_circulation=mosaic,fire_circulation=fireloop,fire_approach_route=fireroute,entrance_route=entrance_route,verification=dict(keyboard_checks=checks,minimum_focus_separation=focus,planning_radius=50,hero_radius=24,keyboard_fps=15,keyboard_speed=283.5,arrival_tolerance=18,key_deadband=8,collision_sliding_required=False))
    manifest.update(entrance_stairs=stairs,reference_family_fit=family_fit)
    (OUT/'Layout-Manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (OUT/'Keyboard-Route-Verification.json').write_text(json.dumps(manifest['verification'],indent=2)+'\n')
    print(json.dumps(dict(stations=stations,focus=focus,checks=checks),indent=2))
    return manifest
if __name__=='__main__':build()
