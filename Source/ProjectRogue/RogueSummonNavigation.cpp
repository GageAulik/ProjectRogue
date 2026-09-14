#include "RogueSummonNavigation.h"
#include "RogueArena.h"

bool RogueSummonNavigation::ClearSegment(const FVector& From,const FVector& To,float Radius,const UObject* Context,bool bBlockWater)
{
    if(bBlockWater&&!ARogueArena::IsWaterPathClear(From,To,Radius,Context))return false;
    const int32 Steps=FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(From,To)/20.f),1,80);
    for(int32 I=1;I<=Steps;++I)
    {
        const FVector P=FMath::Lerp(From,To,float(I)/Steps);
        if(!ARogueArena::IsPositionClear(P,Radius,Context,false,!bBlockWater)) return false;
    }
    return true;
}

bool RogueSummonNavigation::FindRoute(const FVector& From,const FVector& To,
    TFunctionRef<bool(const FVector&,const FVector&)> Clear,TArray<FVector>& OutRoute)
{
    OutRoute.Reset();
    if(Clear(From,To)) {OutRoute.Add(To);return true;}
    // At most 225 visited cells and 1,024 checked short edges per request.
    constexpr int32 Side=17,Center=8,Count=Side*Side;constexpr float Cell=80.f;
    struct FNode {float Cost=MAX_flt;int32 Parent=INDEX_NONE;bool Closed=false;};
    FNode Nodes[Count];const int32 Start=Center+Center*Side;Nodes[Start].Cost=0.f;
    TArray<int32,TInlineAllocator<Count>> Open;Open.Add(Start);int32 Goal=INDEX_NONE,Edges=0;
    const auto Position=[&](int32 I){return From+FVector((I%Side-Center)*Cell,(I/Side-Center)*Cell,0);};
    for(int32 Expanded=0;Expanded<225&&!Open.IsEmpty()&&Edges<1024;++Expanded)
    {
        int32 Best=0;float BestScore=MAX_flt;
        for(int32 I=0;I<Open.Num();++I)
        {const float Score=Nodes[Open[I]].Cost+FVector::Dist2D(Position(Open[I]),To);if(Score<BestScore){BestScore=Score;Best=I;}}
        const int32 Current=Open[Best];Open.RemoveAtSwap(Best);Nodes[Current].Closed=true;
        const FVector P=Position(Current);
        if(FVector::DistSquared2D(P,To)<FMath::Square(150.f)&&Clear(P,To)) {Goal=Current;break;}
        for(int32 Y=-1;Y<=1;++Y) for(int32 X=-1;X<=1;++X)
        {
            if(X==0&&Y==0) continue;
            const int32 NX=Current%Side+X,NY=Current/Side+Y;
            if(NX<0||NY<0||NX>=Side||NY>=Side) continue;
            const int32 Next=NX+NY*Side;if(Nodes[Next].Closed) continue;
            const float Cost=Nodes[Current].Cost+Cell*((X&&Y)?1.414214f:1.f);
            if(Cost>=Nodes[Next].Cost) continue;
            if(++Edges>1024||!Clear(P,Position(Next))) continue;
            if(Nodes[Next].Cost==MAX_flt) Open.Add(Next);
            Nodes[Next].Cost=Cost;Nodes[Next].Parent=Current;
        }
    }
    if(Goal==INDEX_NONE) return false;
    TArray<FVector> Reversed;Reversed.Add(To);
    for(int32 I=Goal;I!=Start&&I!=INDEX_NONE;I=Nodes[I].Parent) Reversed.Add(Position(I));
    for(int32 I=Reversed.Num()-1;I>=0;--I) OutRoute.Add(Reversed[I]);
    return !OutRoute.IsEmpty();
}
