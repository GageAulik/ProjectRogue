#include "RogueEnvironmentLayout.h"
#include "RogueArena.h"
#include "RogueWaterTerrain.h"
#include "Misc/Crc.h"

namespace RogueEnvironmentLayout
{
bool HasContactShadow(FName Kind)
{
    // Ground details already include painted contact shading. Extra shadow
    // planes on tiny candles and weeds add draw calls without readable depth.
    return Kind!=TEXT("Grass")&&Kind!=TEXT("Flowers")&&Kind!=TEXT("Pebbles")&&Kind!=TEXT("Roots")&&
        Kind!=TEXT("Rubble")&&Kind!=TEXT("Reeds")&&Kind!=TEXT("Bank")&&Kind!=TEXT("Candles")&&
        Kind!=TEXT("Branch")&&Kind!=TEXT("BranchB")&&Kind!=TEXT("Canopy")&&Kind!=TEXT("Vine");
}
int32 SceneryComponentCost(FName Kind)
{
    const int32 Shadows=Kind==TEXT("Arch")?2:HasContactShadow(Kind)?1:0;
    const int32 Animation=Kind==TEXT("Brazier")||Kind==TEXT("Shrine")||Kind==TEXT("Candles")||Kind==TEXT("Gate")?1:0;
    return 1+Shadows+Animation;
}
int32 SiteComponentReservation(bool bHasSite,bool bTrial)
{
    // Site plinth; trials additionally keep their floor, twelve animated
    // boundary candles and both grounded broken columns in full.
    return bHasSite?1+(bTrial?1+12*SceneryComponentCost(TEXT("Candles"))+2*SceneryComponentCost(TEXT("BrokenColumn")):0):0;
}
int32 RenderedPieceEstimate(const FLayout& Layout,int32 SiteComponents)
{
    int32 Count=3+SiteComponents+(Layout.bRiver?6:0)+(Layout.Clearing.IsNearlyZero()?0:1);
    for(const auto& P:Layout.Props)Count+=SceneryComponentCost(P.Kind);
    return Count;
}
bool CanPlace(FVector2D P,float Radius,const TArray<FReservation>& Reserved,const TArray<FProp>& Existing)
{
    // Both center lanes and an edge apron remain open in every neighboring chunk.
    // Keeping full visible footprints out also prevents scenery from hiding these routes.
    if(FMath::Abs(P.X)<LaneHalfWidth+Radius||FMath::Abs(P.Y)<LaneHalfWidth+Radius||
        FMath::Abs(P.X)+Radius>HalfChunk-65||FMath::Abs(P.Y)+Radius>HalfChunk-65)return false;
    for(const auto& R:Reserved)
        if(FVector2D::DistSquared(P,R.Center)<FMath::Square(Radius+R.Radius))return false;
    for(const auto& Other:Existing)
        if(FVector2D::DistSquared(P,Other.Position)<FMath::Square(Radius+FMath::Max(Other.BlockerRadius,Other.Size.X*.22f)+28.f))return false;
    return true;
}

FLayout Generate(FIntPoint Coordinate,int32 RunSeed,const TArray<FReservation>& Reserved,int32 SiteComponents)
{
    FLayout Out;
    const uint32 Seed=ARogueArena::ChunkSeed(Coordinate,RunSeed);
    FRandomStream Random(static_cast<int32>(Seed));
    Out.Theme=int32((Seed>>4)%5);
    Out.bRiver=RogueWaterTerrain::HasRiver(Coordinate.X,RunSeed);
    Out.RiverX=RogueWaterTerrain::RiverOffset(Coordinate.X,RunSeed);
    TArray<FReservation> Reservations=Reserved;
    if(Out.bRiver)
        for(int32 I=-4;I<=4;++I)Reservations.Add({FVector2D(Out.RiverX,I*192.f),175.f});
    auto Add=[&](FName Kind,FVector2D P,FVector2D Size,float Blocker)
    {
        const float Footprint=FMath::Max(Blocker,Size.X*.22f);
        if(Out.bRiver&&FMath::Abs(P.X-Out.RiverX)<175.f+Footprint)return false;
        if(!CanPlace(P,Footprint,Reservations,Out.Props))return false;
        Out.Props.Add({Kind,P,Size,Blocker});return true;
    };
    // Rotating which quadrant gets the authored composition varies runs without
    // rotating painted sprites away from their approved camera perspective.
    const int32 Start=Random.RandRange(0,3);
    for(int32 Attempt=0;Attempt<4;++Attempt)
    {
        const int32 Quadrant=(Start+Attempt)%4;
        const FVector2D P((Quadrant&1?1:-1)*Random.FRandRange(380,455),
            (Quadrant&2?1:-1)*Random.FRandRange(375,450));
        if(CanPlace(P,140,Reservations,Out.Props)){Out.Clearing=P;break;}
    }
    if(!Out.Clearing.IsNearlyZero())
    {
        const FVector2D C=Out.Clearing;
        switch(Out.Theme)
        {
        case 0: // Weathered colonnade around an open central space.
            Add(TEXT("Column"),C+FVector2D(-95,-100),{110,240},32);
            Add(TEXT("BrokenColumn"),C+FVector2D(105,-100),{115,125},34);
            Add(TEXT("Brazier"),C+FVector2D(-105,105),{80,125},0);
            Add(TEXT("Urns"),C+FVector2D(110,110),{85,95},24);break;
        case 1: // Burial garden with space between each stone.
            Add(TEXT("Tomb"),C+FVector2D(-100,-100),{155,105},38);
            Add(TEXT("Stele"),C+FVector2D(110,-90),{100,185},26);
            Add(TEXT("Tree"),C+FVector2D(-90,120),{220,295},33);
            Add(TEXT("Candles"),C+FVector2D(105,115),{42,62},0);break;
        case 2: // A woodland pocket, kept away from useful sites and routes.
            Add(TEXT("Tree"),C+FVector2D(-100,-115),{245,315},36);
            Add(TEXT("TreeB"),C+FVector2D(120,100),{240,300},35);
            Add(TEXT("Rock"),C+FVector2D(-115,120),{125,95},33);
            Add(TEXT("Roots"),C+FVector2D(115,-105),{145,105},0);break;
        case 3:
            Add(TEXT("Statue"),C+FVector2D(-85,-100),{155,260},38);
            Add(TEXT("Bench"),C+FVector2D(115,100),{160,90},35);
            Add(TEXT("Brazier"),C+FVector2D(115,-100),{80,130},0);
            Add(TEXT("BrokenColumn"),C+FVector2D(-105,115),{125,130},36);break;
        default:
            Add(TEXT("DeadTree"),C+FVector2D(-115,-100),{245,310},33);
            Add(TEXT("RockB"),C+FVector2D(115,105),{155,120},42);
            Add(TEXT("Rubble"),C+FVector2D(-110,115),{155,90},0);
            Add(TEXT("Amphora"),C+FVector2D(115,-115),{70,100},22);break;
        }
    }
    static const FName Scatter[]={TEXT("Shrub"),TEXT("Rock"),TEXT("Grass"),TEXT("TreeB"),TEXT("Rubble"),TEXT("Flowers"),TEXT("BrokenColumn"),TEXT("Roots")};
    for(int32 Index=0;Index<10;++Index)
    {
        const int32 Kind=Random.RandRange(0,7);
        const bool Tall=Kind==3||Kind==6;
        const FVector2D Size=Tall?FVector2D(Kind==3?205:95,Kind==3?270:125):FVector2D(Random.FRandRange(75,125),Random.FRandRange(65,100));
        const float Blocker=Kind==1?28.f:Kind==3?31.f:Kind==6?29.f:0.f;
        for(int32 Attempt=0;Attempt<24;++Attempt)
            if(Add(Scatter[Kind],{Random.FRandRange(-625,625),Random.FRandRange(-625,625)},Size,Blocker))break;
    }
    // Reserve mandatory terrain, water, bridge and site presentation first.
    // Prune only optional decoration in its deterministic authored priority:
    // the landmark comes before scattered detail, independent of stream order.
    int32 Remaining=MaximumRenderedPieces-(3+SiteComponents+(Out.bRiver?6:0)+(Out.Clearing.IsNearlyZero()?0:1));
    TArray<FProp> Retained;
    for(const auto& P:Out.Props)
    {
        const int32 Cost=SceneryComponentCost(P.Kind);
        if(Cost>Remaining)continue;
        Retained.Add(P);Remaining-=Cost;
    }
    Out.Props=MoveTemp(Retained);
    // Rejected optional decoration is the safe fallback: an open, fully connected
    // room is always preferable to forcing an overlapping or unreachable piece.
    uint32 Signature=HashCombine(Seed,uint32(Out.Theme));
    Signature=HashCombine(Signature,GetTypeHash(Out.Clearing));
    Signature=HashCombine(Signature,uint32(Out.bRiver));
    Signature=HashCombine(Signature,GetTypeHash(Out.RiverX));
    for(const auto& P:Out.Props)
    {
        Signature=HashCombine(Signature,FCrc::StrCrc32(*P.Kind.ToString()));
        Signature=HashCombine(Signature,GetTypeHash(P.Position));
        Signature=HashCombine(Signature,GetTypeHash(P.Size));
        Signature=HashCombine(Signature,GetTypeHash(P.BlockerRadius));
    }
    Out.Signature=Signature?Signature:1;
    return Out;
}

float RevealOpacity(const FBox2D& Bounds,FVector2D Focus,FVector2D Radii,float MinimumOpacity)
{
    if(!Bounds.bIsValid)return 1.f;
    const FVector2D Closest(FMath::Clamp(Focus.X,Bounds.Min.X,Bounds.Max.X),FMath::Clamp(Focus.Y,Bounds.Min.Y,Bounds.Max.Y));
    const FVector2D D=(Closest-Focus)/FVector2D(FMath::Max(1.,Radii.X),FMath::Max(1.,Radii.Y));
    const float T=FMath::Clamp(float(D.Size()),0.f,1.f);
    return FMath::Lerp(MinimumOpacity,1.f,T*T*(3.f-2.f*T));
}
float EaseOpacity(float Current,float Target,float DeltaSeconds)
{
    return FMath::Lerp(Current,Target,1.f-FMath::Exp(-8.f*FMath::Max(0.f,DeltaSeconds)));
}
}
