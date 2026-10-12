"""Register approved asymmetric v6 art without changing its images or transforms.

The room's fixed floor and wall contacts are native-pixel observations. Furniture
contacts are observations on the source sprites, mapped through the approved
crop/size/pivot/facing and exported in actor-local world XY. They are NEVER put
in the fixed room header: moving an editor actor must move its collision too.
Run this before the Unreal import script. This analytical route check is not a
substitute for actual engine movement and editor-transform validation.
"""
from pathlib import Path
import argparse
import functools
import hashlib
import heapq
import json
import math

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'ArtSource/LobbyRestart/Asymmetric-Layers-20261010'
MANIFEST = OUT / 'Layout-v6.json'
LAYOUT = json.loads(MANIFEST.read_text(encoding='utf-8'))
LAYERS = {row['id']: row for row in LAYOUT['layers']}
NATIVE = tuple(LAYOUT['canvas'])
DENSITY = float(LAYOUT['world_units_per_logical_pixel'])
GROUND_SCALE = math.sin(math.radians(-LAYOUT['camera']['pitch']))
ORIGIN = (482, 334)
ARRIVAL = tuple(LAYOUT['character']['foot'])
ENTRANCE_FOOT = (510, 495)
ENTRANCE_APPROACH = (510, 461)
assert NATIVE == (896, 504) and DENSITY == 3
assert LAYOUT['camera']['pitch'] == -50 and LAYOUT['camera']['yaw'] == -45

# Stable gameplay order; interaction points sit on the visible floor in front
# of the corresponding prop, and do not overlap the existing focus-retention
# radius. Foot and rendered transforms come from the manifest, not this trace.
SERVICES = [
    ('DescentGate', 'Portal', (181, 264)),
    ('Armory', 'Chest', (681, 398)),
    ('TalentShrine', 'Rack', (610, 276)),
    ('Memorial', 'Hearth', (219, 332)),
    ('Forge', 'Forge', (662, 319)),
    ('DifficultyLight', 'GoldenRay', (482, 334)),
    ('BlessingAltar', 'Library', (546, 216)),
    ('Dealer', 'Canopy', (363, 294)),
    ('Quests', 'Quest', (472, 249)),
]
STATIONS = [(name, tuple(LAYERS[layer]['foot']), approach)
            for name, layer, approach in SERVICES]

# Exact source background is 1672x941. Trace only visible ground. The rear
# concavity follows masonry feet; the foreground joins the level lower opening.
def background_native(p):
    return (p[0] * 896 / 1672, p[1] * 504 / 941)

FLOOR_SOURCE = [
    (181, 471), (506, 250), (787, 453), (1036, 284), (1490, 616),
    (1515, 648), (1541, 720), (1470, 750), (1388, 796),
    (1280, 824), (1230, 851), (1174, 870), (1150, 893),
    (1067, 941), (820, 941), (752, 909), (673, 886),
    (570, 864), (469, 827), (371, 798), (289, 761),
    (210, 731), (173, 711), (136, 659), (103, 594), (101, 566),
]
FLOOR = [background_native(p) for p in FLOOR_SOURCE]
STATIC_SOURCE = [
    ('WestWallPier', [(165,450),(195,431),(229,456),(229,469),(195,490),(165,474)]),
    ('NorthwestWallPier', [(475,235),(506,215),(536,236),(536,250),(507,270),(477,251)]),
    ('MiddleWallPier', [(756,440),(786,421),(820,442),(820,457),(788,479),(756,459)]),
    ('NortheastWallPier', [(1006,262),(1035,243),(1068,265),(1068,282),(1036,306),(1006,286)]),
    ('EastWallPier', [(1454,595),(1485,573),(1518,600),(1518,620),(1485,640),(1454,618)]),
]
FOOTPRINTS = [(name, -1, [background_native(p) for p in points])
              for name, points in STATIC_SOURCE]

# Ground-contact vertices in original source PNG coordinates. These are base
# footprints, not the complete elevated silhouette. No canopy-cloth, tall ray,
# mirror glass, flame, chimney or weapon overhang becomes an invisible wall.
SOURCE_CONTACTS = {
    'Portal': [
        ('LeftJamb', [(360,1173),(423,1215),(483,1175),(423,1134)]),
        ('RightJamb', [(798,870),(847,905),(907,867),(853,830)]),
    ],
    'Canopy': [
        ('Counter', [(623,1080),(700,1135),(1085,870),(1008,817)]),
        ('WestPost', [(121,744),(140,757),(159,744),(140,731)]),
        ('FrontPost', [(670,1182),(690,1198),(710,1182),(690,1166)]),
        ('EastPost', [(1109,862),(1129,876),(1149,862),(1129,848)]),
        ('RearPost', [(535,432),(555,448),(575,432),(555,416)]),
    ],
    'Forge': [
        ('Furnace', [(400,700),(666,905),(870,762),(604,557)]),
        ('Workbench', [(112,939),(250,844),(554,1057),(396,1170)]),
        ('AnvilBlock', [(930,1032),(984,991),(1110,1023),(1164,1098),
                        (1082,1156),(1025,1180),(957,1127)]),
    ],
}

def sprite_native(layer_id, p):
    layer = LAYERS[layer_id]
    bx, by, bw, bh = layer['bbox']
    u, v = (p[0] - bx) / bw, (p[1] - by) / bh
    if layer.get('flip_x'):
        u = 1 - u
    return (layer['foot'][0] + (u-layer['pivot'][0])*layer['size'][0],
            layer['foot'][1] + (v-layer['pivot'][1])*layer['size'][1])

CONTACTS = {key: [(name, [sprite_native(key, p) for p in points])
                  for name, points in rows] for key, rows in SOURCE_CONTACTS.items()}
# Small furniture has explicit native contact observations. Store them relative
# to the original v6 foot so changing a manifest foot translates the trace.
NATIVE_CONTACTS = {
    'Library': [('Cabinet', [(531,173),(548,189),(567,176),(550,161)])],
    'Rack': [('RackBase', [(592,216),(648,257),(666,246),(610,204)])],
    'Quest': [('MirrorFeet', [(448,216),(455,222),(490,198),(483,192)])],
    'Chest': [('ChestBase', [(681,357),(699,371),(722,354),(704,340)])],
    'Hearth': [('StoneRing', [(140,332),(148,320),(168,315),(189,320),
                             (197,332),(188,344),(168,350),(147,344)])],
}
TRACE_FEET = {'Library':(548,182),'Rack':(630,243),'Quest':(470,212),
              'Chest':(701,366),'Hearth':(168,347)}
for key, rows in NATIVE_CONTACTS.items():
    delta = [LAYERS[key]['foot'][i] - TRACE_FEET[key][i] for i in range(2)]
    CONTACTS[key] = [(name, [(p[0]+delta[0], p[1]+delta[1]) for p in points])
                     for name, points in rows]
PROP_FOOTPRINTS = [(name, station, vertices)
                  for station, (_, layer_id, _) in enumerate(SERVICES)
                  for name, vertices in CONTACTS.get(layer_id, [])]

def native(p):
    return tuple(p)

def plan(p):
    return ((p[0]-ORIGIN[0])*DENSITY, (p[1]-ORIGIN[1])*DENSITY/GROUND_SCALE)

def world(p):
    r, d = p
    return ((r-d)*math.sqrt(.5), (r+d)*math.sqrt(.5))

def source(p):
    return (p[0]/DENSITY+ORIGIN[0], p[1]*GROUND_SCALE/DENSITY+ORIGIN[1])
def distance_to_segment(p, a, b):
    d = (b[0]-a[0], b[1]-a[1])
    t = max(0., min(1., ((p[0]-a[0])*d[0]+(p[1]-a[1])*d[1]) / max(1e-12, d[0]**2+d[1]**2)))
    return math.hypot(p[0]-a[0]-t*d[0], p[1]-a[1]-t*d[1])

def inside(p, polygon):
    hit = False
    for a, b in zip(polygon, polygon[1:]+polygon[:1]):
        if distance_to_segment(p, a, b) < 1e-6:
            return True
        if (a[1] > p[1]) != (b[1] > p[1]) and p[0] < (b[0]-a[0])*(p[1]-a[1])/(b[1]-a[1])+a[0]:
            hit = not hit
    return hit

FLOOR_PLAN = [plan(p) for p in FLOOR]
POLYGONS = [[plan(p) for p in row[2]] for row in FOOTPRINTS + PROP_FOOTPRINTS]

@functools.lru_cache(maxsize=100000)
def clearance(p):
    if not inside(p, FLOOR_PLAN) or any(inside(p, polygon) for polygon in POLYGONS):
        return -1.
    return min(distance_to_segment(p, a, b) for polygon in [FLOOR_PLAN]+POLYGONS
               for a, b in zip(polygon, polygon[1:]+polygon[:1]))

@functools.lru_cache(maxsize=300000)
def clear_segment(a, b, radius=38.):
    count = max(1, math.ceil(math.dist(a, b)/8))
    return all(clearance((a[0]+(b[0]-a[0])*i/count, a[1]+(b[1]-a[1])*i/count)) >= radius
               for i in range(count+1))

def route(a, b):
    """Octilinear ground-plane breadcrumbs with 38WU planned clearance."""
    if min(clearance(a), clearance(b)) < 24:
        raise ValueError(f'Unclear route endpoint: {source(a)} -> {source(b)}, clearances {clearance(a):.2f}/{clearance(b):.2f}')
    cell = 32.
    def nearby(p):
        base = (round(p[0]/cell), round(p[1]/cell))
        options = [(base[0]+x, base[1]+y) for x in range(-4, 5) for y in range(-4, 5)]
        options.sort(key=lambda k: math.dist(p, (k[0]*cell, k[1]*cell)))
        return [k for k in options if clear_segment(p, (k[0]*cell, k[1]*cell), min(38, clearance(p)-.1))][:6]
    starts, goals = nearby(a), nearby(b)
    if not starts or not goals:
        raise ValueError(f'No approach grid connection for {source(b)}')
    target = set(goals)
    queue, cost, previous = [], {}, {}
    def point(k):
        return (k[0]*cell, k[1]*cell)
    for k in starts:
        cost[k] = math.dist(a, point(k))
        heapq.heappush(queue, (cost[k]+math.dist(point(k), b), k))
    found = None
    while queue:
        _, k = heapq.heappop(queue)
        if k in target:
            found = k
            break
        for dx, dy in [(1,0),(-1,0),(0,1),(0,-1),(1,1),(-1,1),(1,-1),(-1,-1)]:
            nxt = (k[0]+dx, k[1]+dy)
            extra = math.hypot(dx,dy)*cell
            trial = cost[k]+extra
            if trial >= cost.get(nxt, math.inf) or not clear_segment(point(k), point(nxt)):
                continue
            cost[nxt], previous[nxt] = trial, k
            heapq.heappush(queue, (trial+math.dist(point(nxt),b), nxt))
    if found is None:
        raise ValueError(f'No route to {source(b)}')
    keys = [found]
    while keys[-1] in previous:
        keys.append(previous[keys[-1]])
    points = [a]+[point(k) for k in reversed(keys)]+[b]
    compact = []
    for p in points:
        if compact and math.dist(compact[-1],p)<1e-5:
            continue
        if len(compact)>1:
            u=(compact[-1][0]-compact[-2][0],compact[-1][1]-compact[-2][1])
            v=(p[0]-compact[-1][0],p[1]-compact[-1][1])
            if abs(u[0]*v[1]-u[1]*v[0])<1e-4 and u[0]*v[0]+u[1]*v[1]>0:
                compact.pop()
        compact.append(p)
    return compact

def f(value):
    return f'{value:.8f}f'

def pair(p):
    return '{'+f(p[0])+','+f(p[1])+'}'

def route_literal(points):
    return ','.join('ToWorld('+pair(p)+')' for p in points)


def emit_header(routes,entrance_route,fire_loop,fire_route,mosaic_route):
    head='''#pragma once

#include "CoreMinimal.h"
#include "RogueWorldProjection.h"

/** Approved asymmetric v6 registration and static room contacts. Generated by
 * Scripts/build_asymmetric_lobby_layout.py; source artwork is never modified.
 * The camera-facing art and invisible world-XY navigation share one mapping. */
namespace RogueLobbyLayout
{
inline constexpr float WorldUnitsPerNativePixel=3.f;
inline constexpr float CameraWidth=1500.f;
inline constexpr float OverviewCameraWidth=2688.f;
inline constexpr float CameraAspect=16.f/9.f;
inline constexpr float GroundScreenScale=.7660444431f;
inline constexpr float ConceptWidth=1672.f;
inline constexpr float ConceptHeight=941.f;
inline constexpr float MasterWidth=896.f;
inline constexpr float MasterHeight=504.f;
inline constexpr float WorldUnitsPerConceptPixel=2688.f/1672.f;
inline constexpr float MosaicSide=590.f; // Ground-space navigation reference, not a painted-edge certificate.
inline constexpr float CourtHalfExtent=MosaicSide*.5f;
inline constexpr float CourtRadius=CourtHalfExtent;
inline constexpr float MerchantHalfWidth=66.f;
inline FVector2D ConceptToNative(float X,float Y)
{return {X*MasterWidth/ConceptWidth,Y*MasterHeight/ConceptHeight};}
inline FVector2D NativeOrigin(){return {482.f,334.f};}
inline FVector2D NativeToPlan(const FVector2D& Pixel)
{const FVector2D D=Pixel-NativeOrigin();return {D.X*3.,D.Y*3./GroundScreenScale};}
inline FVector2D ConceptToPlan(float X,float Y)
{return NativeToPlan(ConceptToNative(X,Y));}
// Historical conversion is retained for unrelated archived diagnostic fixtures.
inline constexpr float ReferenceUnitsToScreenWorld=112.5f;
inline constexpr float ReferenceOriginX=-2.833290577f;
inline constexpr float ReferenceOriginY=4.166604042f;
inline FVector2D ReferenceToPlan(float X,float Y)
{return {(X-ReferenceOriginX)*ReferenceUnitsToScreenWorld,(ReferenceOriginY-Y)*ReferenceUnitsToScreenWorld/GroundScreenScale};}
inline FVector ToWorld(float Right,float Down,float Z=0.f)
{FVector P=RogueWorldProjection::Right()*Right+RogueWorldProjection::Down().GetSafeNormal2D()*Down;P.Z=Z;return P;}
inline FVector ToWorld(const FVector2D& P,float Z=0.f){return ToWorld(P.X,P.Y,Z);}
inline FVector2D ToPlan(const FVector& P)
{return {FVector::DotProduct(P,RogueWorldProjection::Right()),FVector::DotProduct(P,RogueWorldProjection::Down().GetSafeNormal2D())};}
inline FVector ConceptToWorld(float X,float Y){return ToWorld(ConceptToPlan(X,Y));}
inline FVector NativeToWorld(const FVector2D& Pixel){return ToWorld(NativeToPlan(Pixel));}
inline FVector MosaicCenter(){return FVector::ZeroVector;}
inline FVector RingCenter(){return MosaicCenter();}
struct FStation {const TCHAR* Id;FVector2D Foot,Approach;float BlockerRadius;};
inline const FStation* Stations()
{
    static const FStation Values[]={
'''
    for name,foot,approach in STATIONS:
        head+=f'        {{TEXT("{name}"),NativeToPlan({pair(foot)}),NativeToPlan({pair(approach)}),0.f}},\n'
    head+='''    };return Values;
}
inline constexpr int32 StationCount=9;
inline FVector StationFoot(int32 I){return ToWorld(Stations()[FMath::Clamp(I,0,StationCount-1)].Foot);}
inline FVector StationApproach(int32 I){return ToWorld(Stations()[FMath::Clamp(I,0,StationCount-1)].Approach);}
'''
    head+=f'inline FVector Arrival(){{return NativeToWorld({pair(ARRIVAL)});}}\n'
    head+='''inline FVector OverviewCenter(){return ConceptToWorld(ConceptWidth*.5f,ConceptHeight*.5f);}
inline TConstArrayView<FVector2D> FloorOutline()
{
    static const FVector2D Values[]={
'''
    head+=''.join(f'        NativeToPlan({pair(p)}),\n' for p in FLOOR)
    head+='''    };return MakeArrayView(Values);
}
struct FEntranceStair
{const TCHAR* Id;FVector2D Threshold,BoundaryStart,BoundaryEnd;FVector Outward;float Width,Run,Rise;int32 Steps;};
inline TConstArrayView<FEntranceStair> EntranceStairs()
{return {};}
'''
    head+='''inline bool IsEntranceStairEdge(const FVector2D&,const FVector2D&){return false;}
'''
    head+=f'inline FVector EntranceFoot(){{return NativeToWorld({pair(ENTRANCE_FOOT)});}}\n'
    head+=f'inline FVector EntranceApproach(){{return NativeToWorld({pair(ENTRANCE_APPROACH)});}}\n'
    head+='''
inline FVector DepartureActivation(){return StationFoot(0);}
inline bool ContainsPoolActivation(const FVector& P,float Padding=0.f)
{return (ToPlan(P)-Stations()[0].Foot).SizeSquared()<=FMath::Square(FMath::Max(1.f,55.f-Padding));}

// Only architecture is static. Movable service actors own all prop contacts.
struct FColumn {const TCHAR* Id;FVector2D Foot;float Width,Depth,Height;bool bForeground;};
inline TConstArrayView<FColumn> Columns(){return {};}
struct FWallSection {FVector2D Start,End;float Thickness,BaseZ,Height;bool bForeground;};
inline TConstArrayView<FWallSection> WallSections(){return {};}
struct FGroundFootprint {const TCHAR* Id;int32 Station;int32 Count;FVector2D Points[8];};
inline TConstArrayView<FGroundFootprint> GroundFootprints()
{
    static const FGroundFootprint Values[]={
'''
    for name,station,polygon in FOOTPRINTS:
        points=','.join(f'NativeToPlan({pair(p)})' for p in polygon)
        head+=f'        {{TEXT("{name}"),{station},{len(polygon)},{{{points}}}}},\n'
    head+='''    };return MakeArrayView(Values);
}
inline double SegmentDistanceSquared(const FVector2D& P,const FVector2D& A,const FVector2D& B)
{const FVector2D E=B-A;const double T=E.SizeSquared()>UE_DOUBLE_SMALL_NUMBER?FMath::Clamp(FVector2D::DotProduct(P-A,E)/E.SizeSquared(),0.,1.):0.;return FVector2D::DistSquared(P,A+E*T);}
inline bool ContainsPolygonPoint(const FVector2D& P,TConstArrayView<FVector2D> Points)
{
    bool Inside=false;
    for(int32 I=0,J=Points.Num()-1;I<Points.Num();J=I++)
    {const auto& A=Points[J];const auto& B=Points[I];if(SegmentDistanceSquared(P,A,B)<.0001)return true;
        if((A.Y>P.Y)!=(B.Y>P.Y)&&P.X<(B.X-A.X)*(P.Y-A.Y)/(B.Y-A.Y)+A.X)Inside=!Inside;}
    return Inside;
}
inline bool IsArchitectureClear(const FVector& Position,float Radius=0.f)
{
    const FVector2D P=ToPlan(Position);const double Limit=FMath::Max(0.,double(Radius)-.01);
    for(const auto& Footprint:GroundFootprints())
    {
        const TConstArrayView<FVector2D> Polygon(Footprint.Points,Footprint.Count);
        if(ContainsPolygonPoint(P,Polygon))return false;
        for(int32 I=0;I<Polygon.Num();++I)
            if(SegmentDistanceSquared(P,Polygon[I],Polygon[(I+1)%Polygon.Num()])<Limit*Limit)return false;
    }
    return true;
}
// Compatibility metadata is empty: actor-owned furniture cannot leave static blockers.
struct FFurnitureFootprint {int32 Station;const TCHAR* Id;FVector2D HalfExtent;FVector2D CenterOffset=FVector2D::ZeroVector;};
inline TConstArrayView<FFurnitureFootprint> FurnitureFootprints()
{
    static const TArray<FFurnitureFootprint> Values=[]
    {
        TArray<FFurnitureFootprint> Result;
        for(const auto& P:GroundFootprints())if(P.Station>=0)
        {
            FVector2D Min(TNumericLimits<double>::Max(),TNumericLimits<double>::Max()),Max(-TNumericLimits<double>::Max(),-TNumericLimits<double>::Max());
            for(int32 I=0;I<P.Count;++I){const FVector W=ToWorld(P.Points[I]);Min.X=FMath::Min(Min.X,W.X);Min.Y=FMath::Min(Min.Y,W.Y);Max.X=FMath::Max(Max.X,W.X);Max.Y=FMath::Max(Max.Y,W.Y);}
            const FVector Center=StationFoot(P.Station);Result.Add({P.Station,P.Id,(Max-Min)*.5,(Max+Min)*.5-FVector2D(Center)});
        }
        return Result;
    }();return MakeArrayView(Values);
}
inline TConstArrayView<FVector> MosaicCorners()
{
    // Measured painted corners. They are not asserted to be an exact world square.
    static const FVector Values[]={NativeToWorld({483,238}),NativeToWorld({603,329}),NativeToWorld({482,422}),NativeToWorld({365,329})};
    return MakeArrayView(Values);
}
inline TConstArrayView<FVector> ServiceRoute(int32 Index)
{
'''
    for i,points in enumerate(routes):
        head+=f'    static const FVector Route{i}[]={{'+route_literal(points)+'};\n'
    head+='    switch(FMath::Clamp(Index,0,StationCount-1)){\n'
    for i in range(len(routes)):
        head+=f'        case {i}:return MakeArrayView(Route{i});\n'
    head+='    }return MakeArrayView(Route0);\n}\n'
    for name,points in [('MosaicCirculation',mosaic_route),('EntranceRoute',entrance_route),('FireCirculation',fire_loop),('FireApproachRoute',fire_route)]:
        head+=f'inline TConstArrayView<FVector> {name}()\n{{static const FVector Values[]={{'+route_literal(points)+'};return MakeArrayView(Values);}\n'
    head+='''inline bool ContainsFloorPoint(const FVector2D& P){return ContainsPolygonPoint(P,FloorOutline());}
inline bool IsWalkable(const FVector& Position,float Radius=0.f)
{
    const FVector2D P=ToPlan(Position);if(!ContainsFloorPoint(P))return false;
    const double Limit=FMath::Max(0.,double(Radius)-.01);if(Limit==0.)return true;
    const auto Points=FloorOutline();for(int32 I=0;I<Points.Num();++I)
        if(SegmentDistanceSquared(P,Points[I],Points[(I+1)%Points.Num()])<Limit*Limit)return false;
    return true;
}
inline FVector ClampToFloor(const FVector& Position,float Radius)
{
    if(IsWalkable(Position,Radius))return ToWorld(ToPlan(Position));
    const auto Points=FloorOutline();const FVector2D P=ToPlan(Position);double Area=0.;
    for(int32 I=0;I<Points.Num();++I){const auto& A=Points[I];const auto& B=Points[(I+1)%Points.Num()];Area+=A.X*B.Y-B.X*A.Y;}
    const double Inset=FMath::Max(0.,double(Radius))+.02;
    const auto Normal=[Area](const FVector2D& Edge){const auto N=Edge.GetSafeNormal();return Area>0.?FVector2D(-N.Y,N.X):FVector2D(N.Y,-N.X);};
    FVector2D Best=ToPlan(Arrival());double BestDistance=TNumericLimits<double>::Max();
    const auto Consider=[&](const FVector2D& Q){const double Distance=FVector2D::DistSquared(P,Q);if(Distance<BestDistance&&IsWalkable(ToWorld(Q),Radius)){Best=Q;BestDistance=Distance;}};
    for(int32 I=0;I<Points.Num();++I)
    {
        const FVector2D A=Points[I],B=Points[(I+1)%Points.Num()],Edge=B-A,N=Normal(Edge);
        const double T=Edge.SizeSquared()>UE_DOUBLE_SMALL_NUMBER?FMath::Clamp(FVector2D::DotProduct(P-A,Edge)/Edge.SizeSquared(),0.,1.):0.;
        Consider(A+Edge*T+N*Inset);Consider((A+B)*.5+N*Inset);
        const FVector2D PreviousN=Normal(A-Points[(I+Points.Num()-1)%Points.Num()]);
        const FVector2D Bisector=(PreviousN+N).GetSafeNormal();const double Dot=FVector2D::DotProduct(Bisector,N);
        if(Dot>.05)Consider(A+Bisector*(Inset/Dot));
    }
    return ToWorld(Best);
}
}
'''
    (ROOT/'Source/ProjectRogue/RogueLobbyLayout.h').write_text(head,encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='validate without writing output')
    args = parser.parse_args()
    background_hash = hashlib.sha256((OUT/LAYOUT['background']).read_bytes()).hexdigest()
    assert background_hash == LAYOUT['background_sha256'], 'Background changed: retrace the room before registration'
    for layer in LAYOUT['layers']:
        assert hashlib.sha256((OUT/layer['file']).read_bytes()).hexdigest() == layer['source_sha256'], \
            f"Source sprite changed: review {layer['id']} contacts before registration"
    manifest_hash = hashlib.sha256(MANIFEST.read_bytes()).hexdigest()
    arrival = plan(ARRIVAL)
    approaches = [plan(row[2]) for row in STATIONS]
    distances = [math.dist(a,b) for i,a in enumerate(approaches) for b in approaches[i+1:]]
    assert min(distances)>208, f'Interaction retention overlap: {min(distances)}'
    assert clearance(arrival)>38, f'Approved arrival is obstructed: {clearance(arrival)}'
    routes = [route(arrival, p) for p in approaches]
    entrance_route = route(arrival,plan(ENTRANCE_APPROACH))
    assert clear_segment(plan(ENTRANCE_APPROACH),plan(ENTRANCE_FOOT),24), 'Level opening must be walkable'
    fire = plan(tuple(LAYERS['Flame']['foot']))
    fire_radius = 153.
    fire_loop = [(fire[0]+fire_radius*math.cos(i*math.pi/4),
                  fire[1]+fire_radius*math.sin(i*math.pi/4)) for i in range(9)]
    for a,b in zip(fire_loop,fire_loop[1:]):
        assert clear_segment(a,b,24), f'Fire loop obstructed near native{source(a)}'
    fire_route = route(arrival,fire_loop[0])
    mosaic = [(483,238),(603,329),(482,422),(365,329),(483,238)]
    mosaic_route = route(arrival,plan(mosaic[0])) + [plan(p) for p in mosaic[1:]]
    mosaic_route += list(reversed(route(arrival,plan(mosaic[0]))))[1:]
    for a,b in zip(mosaic_route,mosaic_route[1:]):
        assert clear_segment(a,b,24), f'Mosaic edge obstructed near native{source(a)}'
    rows = []
    for index, ((name, layer_id, approach), (_, foot, _)) in enumerate(zip(SERVICES, STATIONS)):
        foot_world, approach_world = world(plan(foot)), world(plan(approach))
        polygons = []
        for contact_id, points in CONTACTS.get(layer_id, []):
            local = [[world(plan(p))[i]-foot_world[i] for i in range(2)] for p in points]
            for local_point, native_point in zip(local, points):
                reconstructed = tuple(local_point[i]+foot_world[i] for i in range(2))
                assert math.dist(reconstructed, world(plan(native_point))) < 1e-8
            polygons.append(dict(id=contact_id, points=local, native_vertices=points))
        rows.append(dict(index=index,id=name,layer_id=layer_id,
                         native_foot=foot,native_approach=approach,
                         world_foot=[*foot_world,0],
                         interaction_offset=[approach_world[0]-foot_world[0],approach_world[1]-foot_world[1],0],
                         blocker_radius=0,blocker_offset=[0,0,0],contact_polygons=polygons,
                         approach_clearance=clearance(plan(approach)),route_plan=routes[index]))
    data = dict(schema_version=1,manifest='Layout-v6.json',manifest_sha256=manifest_hash,
                background=LAYOUT['background'],background_sha256=background_hash,
                native_canvas=NATIVE,native_origin=ORIGIN,
                world_units_per_logical_pixel=DENSITY,ground_screen_scale=GROUND_SCALE,
                world_coverage=[NATIVE[0]*DENSITY,NATIVE[1]*DENSITY],
                native_arrival=ARRIVAL,arrival_clearance=clearance(arrival),
                floor_outline_native=FLOOR,static_contacts=[dict(id=n,station=s,native_vertices=p) for n,s,p in FOOTPRINTS],
                stations=rows,minimum_approach_separation=min(distances),
                entrance=dict(kind='level foreground opening',native_foot=ENTRANCE_FOOT,
                              native_approach=ENTRANCE_APPROACH,stair_runs=0),
                validation=dict(hero_radius=24,planned_route_clearance=38,
                                mosaic_perimeter_clear=True,campfire_circulation_clear=True,
                                all_service_routes_clear=True),
                limitations=['Contact bases and floor boundary are manually traced, not exact mesh reconstruction.',
                             'Static room geometry contains no movable prop contacts.',
                             'Local contact polygons and interaction offsets must follow editor actor transforms.',
                             'Engine movement, visual registration and edited-transform persistence need separate validation.'])
    if not args.check:
        (OUT/'Editor-Registration.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
        emit_header(routes,entrance_route,fire_loop,fire_route,mosaic_route)
    print(json.dumps(dict(stations=[dict(id=r['id'],clearance=round(r['approach_clearance'],2),contacts=len(r['contact_polygons']),waypoints=len(r['route_plan'])) for r in rows],
                          minimum_approach_separation=min(distances),arrival_clearance=clearance(arrival),
                          background_sha256=background_hash,check_only=args.check),indent=2))


if __name__=='__main__':
    main()
