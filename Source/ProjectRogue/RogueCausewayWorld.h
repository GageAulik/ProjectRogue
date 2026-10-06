#pragma once

#include "CoreMinimal.h"
#include "RogueWorldInteraction.h"

/** Unbounded logical-space bridge; local rectangles drive drawing, collision and routes. */
namespace RogueCausewayWorld
{
inline constexpr double AuthoredStart=-24000.,AuthoredEnd=24000.,CoreHalfWidth=900.;
inline constexpr double ModuleLength=6144.,FirstOuterCourt=30720.,CourtHalfLength=1024.,CourtHalfWidth=1440.;
inline constexpr int32 ChunkSize=1536;
inline constexpr int32 ExplorationScrollChunks=15;
inline constexpr double DivineSparkDistance=110592.,ProgressionDistanceMultiplier=3.;
inline FVector ProgressionPosition(FVector Previous)
{return FVector(Previous.X*ProgressionDistanceMultiplier,Previous.Y,Previous.Z);}
inline FVector Axis() { return FVector::ForwardVector; }
inline FVector Across() { return FVector::RightVector; }
struct FRect
{
    double MinX,MaxX,MinY,MaxY;
    bool Contains(FVector P,double Margin=0.) const
    {return P.X>=MinX+Margin&&P.X<=MaxX-Margin&&P.Y>=MinY+Margin&&P.Y<=MaxY-Margin;}
};
inline const TArray<FRect>& AuthoredCourts()
{
    static const TArray<FRect> R=[]
    {
        TArray<FRect> Out;
        // Broad courts preserve lateral movement at each finite discovery and
        // at the two scroll/chalice approaches. All overlap the central deck.
        for(double OriginalX:{-21504.,-18432.,-13824.,-12288.,-7680.,-6144.,-3072.,0.,4608.,7680.,9216.,12288.,13824.,16896.,19968.,22528.})
        {
            const double X=OriginalX*ProgressionDistanceMultiplier;
            Out.Add({X-CourtHalfLength,X+CourtHalfLength,-CourtHalfWidth,CourtHalfWidth});
        }
        return Out;
    }();return R;
}
inline double NearestOuterCourt(double X)
{return FMath::RoundToDouble(X/ModuleLength)*ModuleLength;}
inline bool IsOuterCourt(double X) {return FMath::Abs(X)>=FirstOuterCourt;}
inline TArray<FRect> Floors(const FRect& Query)
{
    // Only the requested neighborhood is enumerated. No world-size cache or
    // repeated site records are created as the origin moves along the bridge.
    TArray<FRect> Out={{Query.MinX,Query.MaxX,-CoreHalfWidth,CoreHalfWidth}};
    for(const FRect& R:AuthoredCourts())if(R.MaxX>=Query.MinX&&R.MinX<=Query.MaxX)Out.Add(R);
    const int64 First=FMath::CeilToInt64((Query.MinX-CourtHalfLength)/ModuleLength);
    const int64 Last=FMath::FloorToInt64((Query.MaxX+CourtHalfLength)/ModuleLength);
    for(int64 Index=First;Index<=Last;++Index)
    {
        const double X=double(Index)*ModuleLength;
        if(IsOuterCourt(X))Out.Add({X-CourtHalfLength,X+CourtHalfLength,-CourtHalfWidth,CourtHalfWidth});
    }
    return Out;
}
inline const TArray<FRect>& Gaps()
{
    // Broken outer coping is impassable. The three inner lanes stay connected.
    static const TArray<FRect> R={{-16768.,-16256.,760.,1600.},{-10752.,-10240.,-1600.,-760.},
        {2048.,2560.,760.,1600.},{15360.,15872.,-1600.,-760.},{20992.,21376.,760.,1600.}};
    return R;
}
inline double HalfWidthAt(double Along)
{
    for(const FRect& R:AuthoredCourts())if(Along>=R.MinX&&Along<=R.MaxX)return CourtHalfWidth;
    const double X=NearestOuterCourt(Along);
    return IsOuterCourt(X)&&FMath::Abs(Along-X)<=CourtHalfLength?CourtHalfWidth:CoreHalfWidth;
}
inline bool IsWalkable(FVector P,double Radius=0.)
{
    Radius=FMath::Max(0.,Radius);
    bool OnFloor=FMath::Abs(P.Y)<=CoreHalfWidth-Radius;
    if(!OnFloor)for(const FRect& R:AuthoredCourts())if(R.Contains(P,Radius)){OnFloor=true;break;}
    if(!OnFloor)
    {
        const double X=NearestOuterCourt(P.X);
        OnFloor=IsOuterCourt(X)&&FMath::Abs(P.X-X)<=CourtHalfLength-Radius&&FMath::Abs(P.Y)<=CourtHalfWidth-Radius;
    }
    if(!OnFloor)return false;
    for(const FRect& G:Gaps())if(G.Contains(P,-FMath::Max(0.,Radius)))return false;
    return true;
}
inline FVector ClampToWalkable(FVector P,double Radius=32.)
{
    P.Z=0.;Radius=FMath::Clamp(Radius,0.,CoreHalfWidth-1.);
    if(IsWalkable(P,Radius))return P;
    FVector Best(P.X,0,0);double Distance=FVector::DistSquared2D(P,Best);
    for(const FRect& R:Floors({P.X-ModuleLength,P.X+ModuleLength,-CourtHalfWidth,CourtHalfWidth}))
    {
        FVector Q(FMath::Clamp(P.X,R.MinX+Radius,R.MaxX-Radius),FMath::Clamp(P.Y,R.MinY+Radius,R.MaxY-Radius),0);
        for(const FRect& G:Gaps())if(G.Contains(Q,-Radius))Q.Y=G.MinY>0.?G.MinY-Radius-.01:G.MaxY+Radius+.01;
        const double D=FVector::DistSquared2D(P,Q);if(D<Distance&&IsWalkable(Q,Radius)){Best=Q;Distance=D;}
    }return Best;
}
inline bool IsSegmentClear(FVector From,FVector To,double Radius=0.)
{
    // Most pursuit and formation motion stays inside the uninterrupted inner
    // deck. Its convex bounds need no repeated floor tests per moving enemy.
    if(FMath::Abs(From.Y)+Radius<759.99&&FMath::Abs(To.Y)+Radius<759.99)return true;
    // Long objective routes use the uninterrupted inner deck. This avoids
    // undersampling narrow breaks or scanning arbitrarily many modules.
    if(FVector::DistSquared2D(From,To)>FMath::Square(ModuleLength*8.))return false;
    const int32 Steps=FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(From,To)/24.),1,4096);
    for(int32 I=0;I<=Steps;++I)if(!IsWalkable(FMath::Lerp(From,To,double(I)/Steps),Radius))return false;
    return true;
}
inline FVector ResolveSegment(FVector From,FVector To,double Radius)
{
    From=ClampToWalkable(From,Radius);To.Z=0.;
    if(FMath::Abs(From.Y)+Radius<759.99&&FMath::Abs(To.Y)+Radius<759.99)return To;
    // Gameplay motion is local. Bound an exceptional displacement so every
    // tested step remains fine enough to respect a broken edge.
    To=From+(To-From).GetClampedToMaxSize(20.*4096.);
    const int32 Steps=FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(From,To)/20.),1,4096);
    const FVector Step=(To-From)/Steps;FVector Out=From;
    for(int32 I=0;I<Steps;++I)
    {
        const FVector Next=Out+Step;
        if(IsWalkable(Next,Radius)){Out=Next;continue;}
        const FVector Along(Next.X,Out.Y,0),Side(Out.X,Next.Y,0);
        if(IsWalkable(Along,Radius))Out=Along;
        if(IsWalkable(FVector(Out.X,Side.Y,0),Radius))Out.Y=Side.Y;
    }return Out;
}
inline void Route(FVector From,FVector To,TArray<FVector>& Out,double Radius=40.)
{
    Out.Reset();From=ClampToWalkable(From,Radius);To=ClampToWalkable(To,Radius);Out.Add(From);
    if(!IsSegmentClear(From,To,Radius))
    {const FVector A(From.X,0,0),B(To.X,0,0);if(!From.Equals(A,.01))Out.Add(A);if(!A.Equals(B,.01))Out.Add(B);}
    if(!Out.Last().Equals(To,.01))Out.Add(To);
}
inline FVector SteeringTarget(FVector From,FVector Goal,double Radius)
{TArray<FVector> Points;Route(From,Goal,Points,Radius);return Points.Num()>1?Points[1]:Points[0];}
struct FSite {FVector Position;ERogueWorldSite Kind;};
inline const TArray<FSite>& Sites()
{
    static const TArray<FSite> List={
        {ProgressionPosition({-18432,1160,0}),ERogueWorldSite::MemorialBrazier},{ProgressionPosition({4608,-1160,0}),ERogueWorldSite::MemorialBrazier},{ProgressionPosition({19968,1160,0}),ERogueWorldSite::MemorialBrazier},
        {ProgressionPosition({-12288,-1160,0}),ERogueWorldSite::FuneraryAlcove},{ProgressionPosition({9216,1160,0}),ERogueWorldSite::FuneraryAlcove},{ProgressionPosition({16896,-1160,0}),ERogueWorldSite::FuneraryAlcove},
        {ProgressionPosition({-6144,0,0}),ERogueWorldSite::CausewayGuardian},{ProgressionPosition({-3072,440,0}),ERogueWorldSite::Shrine},{ProgressionPosition({12288,-440,0}),ERogueWorldSite::Shrine}};
    return List;
}
inline FIntPoint ChunkFor(FVector P)
{return {int32(FMath::FloorToInt((P.X+ChunkSize*.5)/ChunkSize)),int32(FMath::FloorToInt((P.Y+ChunkSize*.5)/ChunkSize))};}
inline bool DescribeSite(FIntPoint Key,ERogueWorldSite& Kind,FVector& Relative)
{
    for(const FSite& S:Sites())if(ChunkFor(S.Position)==Key)
    {Kind=S.Kind;Relative=S.Position-FVector(double(Key.X)*ChunkSize,double(Key.Y)*ChunkSize,0);return true;}return false;
}
inline bool IsDiscovery(ERogueWorldSite Kind)
{return Kind==ERogueWorldSite::MemorialBrazier||Kind==ERogueWorldSite::FuneraryAlcove||Kind==ERogueWorldSite::CausewayGuardian;}
}
