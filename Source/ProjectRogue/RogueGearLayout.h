#pragma once
#include "CoreMinimal.h"

namespace RogueGearLayout
{
    constexpr int32 Columns=8, Rows=5, PerPage=Columns*Rows;
    inline FBox2D Collection() { return FBox2D(FVector2D(72,192),FVector2D(790,815)); }
    inline FBox2D Cell(int32 Index) { const FVector2D P(108+(Index%Columns)*82,294+(Index/Columns)*82); return FBox2D(P,P+FVector2D(74,74)); }
    inline FBox2D Slot(int32 Index)
    {
        static const FVector2D Positions[]={ {858,469},{1056,469},{1056,687},{1254,359},{1056,578},{1254,469},{858,687},{1254,687},{1056,359} };
        const FVector2D P=Positions[FMath::Clamp(Index,0,8)]; return FBox2D(P,P+FVector2D(72,72));
    }
    inline FBox2D Anvil() { return FBox2D(FVector2D(846,302),FVector2D(1338,420)); }
    inline bool Contains(const FBox2D& Box,FVector2D Point) { return Box.bIsValid && Point.X>=Box.Min.X&&Point.X<=Box.Max.X&&Point.Y>=Box.Min.Y&&Point.Y<=Box.Max.Y; }
}

struct FRogueGearRegion
{
    FBox2D Bounds;
    FGuid ItemId;
    int32 Slot=INDEX_NONE;
    FName HitId;
};
