#pragma once

#include "CoreMinimal.h"
#include "RogueWorldInteraction.h"

/** Finite logical-space floor. The same rectangles drive drawing, collision and routes. */
namespace RogueCausewayWorld
{
inline constexpr double Start=-24000.,End=24000.,Length=End-Start,CoreHalfWidth=900.;
inline constexpr int32 ChunkSize=1536;
inline FVector Axis() { return FVector::ForwardVector; }
inline FVector Across() { return FVector::RightVector; }
struct FRect
{
    double MinX,MaxX,MinY,MaxY;
    bool Contains(FVector P,double Margin=0.) const
    {return P.X>=MinX+Margin&&P.X<=MaxX-Margin&&P.Y>=MinY+Margin&&P.Y<=MaxY-Margin;}
};
inline const TArray<FRect>& Floors()
{
    static const TArray<FRect> R=[]
    {
        TArray<FRect> Out={{Start,End,-CoreHalfWidth,CoreHalfWidth}};
        // Broad courts preserve lateral movement at each finite discovery and
        // at the two scroll/chalice approaches. All overlap the central deck.
        for(double X:{-21504.,-18432.,-13824.,-12288.,-7680.,-6144.,-3072.,0.,4608.,7680.,9216.,12288.,13824.,16896.,19968.,22528.})
            Out.Add({FMath::Max(Start,X-1024.),FMath::Min(End,X+1024.),-1440.,1440.});
        return Out;
    }();return R;
}
inline const TArray<FRect>& Gaps()
{
    // Broken outer coping is impassable. The three inner lanes stay connected.
    static const TArray<FRect> R={{-16768.,-16256.,760.,1600.},{-10752.,-10240.,-1600.,-760.},
        {2048.,2560.,760.,1600.},{15360.,15872.,-1600.,-760.},{20992.,21376.,760.,1600.}};
    return R;
}
inline double HalfWidthAt(double Along)
{double W=0.;for(const FRect& R:Floors())if(Along>=R.MinX&&Along<=R.MaxX)W=FMath::Max(W,FMath::Max(FMath::Abs(R.MinY),FMath::Abs(R.MaxY)));return W;}
inline bool IsWalkable(FVector P,double Radius=0.)
{
    bool OnFloor=false;for(const FRect& R:Floors())if(R.Contains(P,FMath::Max(0.,Radius))){OnFloor=true;break;}
    if(!OnFloor)return false;
    for(const FRect& G:Gaps())if(G.Contains(P,-FMath::Max(0.,Radius)))return false;
    return true;
}
inline FVector ClampToWalkable(FVector P,double Radius=32.)
{
    P.Z=0.;Radius=FMath::Clamp(Radius,0.,CoreHalfWidth-1.);
    if(IsWalkable(P,Radius))return P;
    FVector Best(FMath::Clamp(P.X,Start+Radius,End-Radius),0,0);double Distance=FVector::DistSquared2D(P,Best);
    for(const FRect& R:Floors())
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
    const FRect Inner={Start,End,-759.99,759.99};
    if(Inner.Contains(From,Radius)&&Inner.Contains(To,Radius))return true;
    const int32 Steps=FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(From,To)/24.),1,4096);
    for(int32 I=0;I<=Steps;++I)if(!IsWalkable(FMath::Lerp(From,To,double(I)/Steps),Radius))return false;
    return true;
}
inline FVector ResolveSegment(FVector From,FVector To,double Radius)
{
    From=ClampToWalkable(From,Radius);To.Z=0.;
    const FRect Inner={Start,End,-759.99,759.99};
    if(Inner.Contains(From,Radius)&&Inner.Contains(To,Radius))return To;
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
        {{-18432,1160,0},ERogueWorldSite::MemorialBrazier},{{4608,-1160,0},ERogueWorldSite::MemorialBrazier},{{19968,1160,0},ERogueWorldSite::MemorialBrazier},
        {{-12288,-1160,0},ERogueWorldSite::FuneraryAlcove},{{9216,1160,0},ERogueWorldSite::FuneraryAlcove},{{16896,-1160,0},ERogueWorldSite::FuneraryAlcove},
        {{-6144,0,0},ERogueWorldSite::CausewayGuardian},{{-3072,440,0},ERogueWorldSite::Shrine},{{12288,-440,0},ERogueWorldSite::Shrine}};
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
