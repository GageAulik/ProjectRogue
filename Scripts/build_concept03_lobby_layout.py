"""Register the Concept03 production master and its playable ground geometry.

This does not modify any image. Source-pixel observations map into the one
896x504 logical master, then into the approved orthographic world basis.
Ground polygons describe contact footprints, not the full painted silhouettes.
"""
from pathlib import Path
import heapq
import json
import math

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'ArtSource/LobbyRestart/Concept03-20261010'
SOURCE = (1672, 941)
NATIVE = (896, 504)
DENSITY = 3.0
GROUND_SCALE = math.sin(math.radians(50))
ORIGIN = (870, 558)
ARRIVAL = (598, 675)
ENTRANCE_FOOT = (930, 927)
ENTRANCE_APPROACH = (935, 884)

# The stable services retain their existing gameplay order and IDs. The
# DifficultyLight service belongs to the new isolated inscribed pillar.
STATIONS = [
    ('DescentGate', (177, 626), (295, 709)),
    ('Armory', (1414, 681), (1340, 730)),
    ('TalentShrine', (1325, 358), (1220, 388)),
    ('Memorial', (870, 816), (982, 798)),
    ('Forge', (1295, 630), (1174, 641)),
    ('DifficultyLight', (456, 684), (550, 740)),
    ('BlessingAltar', (1535, 700), (1478, 737)),
    ('Dealer', (792, 355), (801, 430)),
    ('Quests', (355, 434), (433, 535)),
]

# One continuous observed paving boundary. The rejected lower stairs are gone;
# one level causeway reaches the bottom of the final dark production master.
FLOOR = [
    (133, 629), (203, 605), (235, 555), (306, 550), (323, 529),
    (513, 390), (557, 354), (604, 374), (649, 427), (734, 372),
    (920, 342), (984, 318), (1043, 357), (1115, 324), (1216, 287),
    (1438, 409), (1468, 481), (1520, 510), (1568, 563), (1580, 730),
    (1518, 762), (1414, 779), (1285, 827), (1188, 850), (1129, 872),
    (1110, 892), (1039, 914), (1010, 941), (836, 941), (845, 899),
    (800, 876), (760, 862), (713, 834), (662, 855), (619, 824),
    (551, 802), (491, 769), (410, 765), (362, 753), (299, 781),
    (225, 773), (151, 694),
]

# These bases are derived from the final Master.png, not the old room or the
# earlier concepts. Overhanging cloth, flames and tall silhouettes are excluded.
FOOTPRINTS = [
    ('PortalThreshold', 0, [(127, 622), (176, 592), (229, 624), (179, 659)]),
    ('StorageChest', 1, [(1368, 674), (1415, 643), (1468, 677), (1419, 711)]),
    ('EquipmentBench', 2, [(1220, 289), (1257, 269), (1442, 377), (1403, 405)]),
    ('EquipmentBookcase', 2, [(1097, 307), (1148, 279), (1212, 317), (1157, 351)]),
    ('CampfireHearth', 3, [(825, 806), (837, 789), (869, 779), (901, 790),
                            (919, 813), (906, 832), (872, 844), (839, 832)]),
    ('MerchantCounter', 4, [(1215, 596), (1263, 565), (1371, 639), (1321, 674)]),
    ('DifficultyPillar', 5, [(390, 676), (454, 637), (522, 682), (464, 725)]),
    ('LibraryCabinet', 6, [(1484, 698), (1533, 668), (1580, 706), (1532, 737)]),
    ('CanopyCounter', 7, [(743, 329), (811, 287), (866, 324), (798, 367)]),
    ('CanopyLeftCrate', 7, [(696, 357), (724, 338), (758, 362), (729, 382)]),
    ('MonumentPlinth', 8, [(211, 358), (336, 281), (486, 386), (361, 469)]),
    ('CanopyLeftSupport', -1, [(589, 391), (646, 352), (711, 394), (650, 434)]),
    ('CanopyRightSupport', -1, [(875, 319), (918, 288), (966, 322), (920, 353)]),
    ('RearWestPillar', -1, [(511, 331), (563, 295), (615, 332), (560, 371)]),
    ('RearEastPillar', -1, [(987, 330), (1043, 292), (1102, 333), (1042, 374)]),
    ('EastCornerPillar', -1, [(1447, 487), (1510, 442), (1570, 487), (1508, 533)]),
    ('MerchantCavernBase', -1, [(1187, 513), (1300, 429), (1442, 506),
                                 (1448, 601), (1392, 636), (1364, 557), (1271, 504), (1216, 542)]),
]

def native(p):
    return (p[0] * NATIVE[0] / SOURCE[0], p[1] * NATIVE[1] / SOURCE[1])

def plan(p):
    n, o = native(p), native(ORIGIN)
    return ((n[0]-o[0])*DENSITY, (n[1]-o[1])*DENSITY/GROUND_SCALE)

def world(p):
    r, d = p
    return ((r-d)*math.sqrt(.5), (r+d)*math.sqrt(.5))

def source(p):
    n = native(ORIGIN)
    return ((p[0]/DENSITY+n[0])*SOURCE[0]/NATIVE[0],
            (p[1]*GROUND_SCALE/DENSITY+n[1])*SOURCE[1]/NATIVE[1])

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
POLYGONS = [[plan(p) for p in row[2]] for row in FOOTPRINTS]

def clearance(p):
    if not inside(p, FLOOR_PLAN) or any(inside(p, polygon) for polygon in POLYGONS):
        return -1.
    return min(distance_to_segment(p, a, b) for polygon in [FLOOR_PLAN]+POLYGONS
               for a, b in zip(polygon, polygon[1:]+polygon[:1]))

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

def main():
    arrival = plan(ARRIVAL)
    approaches = [plan(row[2]) for row in STATIONS]
    distances = [math.dist(a,b) for i,a in enumerate(approaches) for b in approaches[i+1:]]
    assert min(distances)>208, f'Interaction retention overlap: {min(distances)}'
    routes = [route(arrival, p) for p in approaches]
    entrance_route=route(arrival,plan(ENTRANCE_APPROACH))
    assert clear_segment(plan(ENTRANCE_APPROACH),plan(ENTRANCE_FOOT),24), 'Level causeway must be walkable to its exit edge'
    # This loop is a ground-space circle, so the screen route is an ellipse.
    fire=plan(STATIONS[3][1]);radius=135.
    fire_loop=[(fire[0]+radius*math.cos(i*math.pi/4),fire[1]+radius*math.sin(i*math.pi/4)) for i in range(9)]
    for a,b in zip(fire_loop,fire_loop[1:]):
        assert clear_segment(a,b,24), f'Fire loop obscured near {source(a)}'
    fire_route=route(arrival,fire_loop[0])
    mosaic_source=[(635,553),(870,388),(1110,555),(870,732),(635,553)]
    mosaic_route=[arrival]+[plan(p) for p in mosaic_source]+[arrival]
    for a,b in zip(mosaic_route,mosaic_route[1:]):
        assert clear_segment(a,b,24),f'Mosaic circulation obscured near {source(a)}'
    rows=[]
    for i,(name,foot,approach) in enumerate(STATIONS):
        rows.append(dict(index=i,id=name,source_foot=foot,source_approach=approach,
                         native_foot=native(foot),native_approach=native(approach),
                         plan_foot=plan(foot),plan_approach=plan(approach),
                         approach_clearance=clearance(plan(approach)),route_plan=routes[i]))
    data=dict(master='Master.png',source_canvas=SOURCE,native_canvas=NATIVE,
              world_units_per_logical_pixel=DENSITY,source_origin=ORIGIN,
              native_origin=native(ORIGIN),world_coverage=[NATIVE[0]*DENSITY,NATIVE[1]*DENSITY],
              ground_screen_scale=GROUND_SCALE,source_arrival=ARRIVAL,
              floor_outline_source=FLOOR,footprints=[dict(id=n,station=s,source_vertices=v) for n,s,v in FOOTPRINTS],
              stations=rows,minimum_approach_separation=min(distances),
              entrance=dict(kind='single level causeway',source_foot=ENTRANCE_FOOT,
                            source_approach=ENTRANCE_APPROACH,stair_runs=0),
              limitations=['Ground contacts and paving boundary are manually traced from the final production master.',
                           'Painted architecture is not certified as an exact mathematical projection.',
                           'This analytical route check does not replace actual engine movement validation.'])
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'Layout-Registration.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    head='''#pragma once

#include "CoreMinimal.h"
#include "RogueWorldProjection.h"

/** Concept03 registration and ground contacts. Generated by
 * Scripts/build_concept03_lobby_layout.py; source artwork is never modified.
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
inline FVector2D NativeOrigin(){return ConceptToNative(870.f,558.f);}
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
        head+=f'        {{TEXT("{name}"),ConceptToPlan({f(foot[0])},{f(foot[1])}),ConceptToPlan({f(approach[0])},{f(approach[1])}),0.f}},\n'
    head+='''    };return Values;
}
inline constexpr int32 StationCount=9;
inline FVector StationFoot(int32 I){return ToWorld(Stations()[FMath::Clamp(I,0,StationCount-1)].Foot);}
inline FVector StationApproach(int32 I){return ToWorld(Stations()[FMath::Clamp(I,0,StationCount-1)].Approach);}
'''
    head+=f'inline FVector Arrival(){{return ConceptToWorld({f(ARRIVAL[0])},{f(ARRIVAL[1])});}}\n'
    head+='''inline FVector OverviewCenter(){return ConceptToWorld(ConceptWidth*.5f,ConceptHeight*.5f);}
inline TConstArrayView<FVector2D> FloorOutline()
{
    static const FVector2D Values[]={
'''
    head+=''.join(f'        ConceptToPlan({f(p[0])},{f(p[1])}),\n' for p in FLOOR)
    head+='''    };return MakeArrayView(Values);
}
struct FEntranceStair
{const TCHAR* Id;FVector2D Threshold,BoundaryStart,BoundaryEnd;FVector Outward;float Width,Run,Rise;int32 Steps;};
inline TConstArrayView<FEntranceStair> EntranceStairs()
{return {};}
'''
    head+='''inline bool IsEntranceStairEdge(const FVector2D&,const FVector2D&){return false;}
'''
    head+=f'inline FVector EntranceFoot(){{return ConceptToWorld({f(ENTRANCE_FOOT[0])},{f(ENTRANCE_FOOT[1])});}}\n'
    head+=f'inline FVector EntranceApproach(){{return ConceptToWorld({f(ENTRANCE_APPROACH[0])},{f(ENTRANCE_APPROACH[1])});}}\n'
    head+='''
inline FVector DepartureActivation(){return StationFoot(0);}
inline bool ContainsPoolActivation(const FVector& P,float Padding=0.f)
{return (ToPlan(P)-Stations()[0].Foot).SizeSquared()<=FMath::Square(FMath::Max(1.f,55.f-Padding));}

// Old procedural scenery does not provide collision for the rebuilt room.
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
        points=','.join(f'ConceptToPlan({f(p[0])},{f(p[1])})' for p in polygon)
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
// Compatibility metadata for unrelated world fixtures. Actual collision uses
// the polygons above; these rectangles are only their world-axis bounding boxes.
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
    static const FVector Values[]={ConceptToWorld(870,362),ConceptToWorld(1133,555),ConceptToWorld(869,763),ConceptToWorld(613,551)};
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
    print(json.dumps(dict(stations=[dict(id=r['id'],clearance=round(r['approach_clearance'],2),waypoints=len(r['route_plan'])) for r in rows],minimum_approach_separation=min(distances),native=NATIVE,coverage=data['world_coverage']),indent=2))

if __name__=='__main__':
    main()
