#pragma once
#include "CoreMinimal.h"

namespace RogueGearLayout
{
    constexpr int32 Columns=8, Rows=5, PerPage=Columns*Rows;
    inline FBox2D Collection() { return FBox2D(FVector2D(72,192),FVector2D(790,815)); }
    inline FBox2D Cell(int32 Index) { const FVector2D P(108+(Index%Columns)*82,294+(Index/Columns)*82); return FBox2D(P,P+FVector2D(74,74)); }
    inline FBox2D Slot(int32 Index)
    {
        static const FVector2D Positions[]={ {1018,478},{1138,478},{1138,687},{1258,383},{1138,573},{1258,478},{1018,647},{1258,647},{1138,383} };
        const FVector2D P=Positions[FMath::Clamp(Index,0,8)]; return FBox2D(P,P+FVector2D(72,72));
    }
    inline FBox2D Anvil() { return FBox2D(FVector2D(970,292),FVector2D(1210,454)); }
    inline bool Contains(const FBox2D& Box,FVector2D Point) { return Box.bIsValid && Point.X>=Box.Min.X&&Point.X<=Box.Max.X&&Point.Y>=Box.Min.Y&&Point.Y<=Box.Max.Y; }
}

struct FRogueGearRegion
{
    FBox2D Bounds;
    FGuid ItemId;
    int32 Slot=INDEX_NONE;
    FName HitId;
};
