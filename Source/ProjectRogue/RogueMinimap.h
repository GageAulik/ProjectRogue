#pragma once
#include "CoreMinimal.h"
#include "RogueTypes.h"
#include "RogueWorldProjection.h"

namespace RogueMinimap
{
    // Markers and the player arrow share the actual world camera's projected
    // bearing, so turning the environment never reverses the map directions.
    inline FVector2D ProjectWorldVector(const FVector& Vector)
    {
        return FVector2D(FVector::DotProduct(Vector,RogueWorldProjection::Right()),
            -FVector::DotProduct(Vector,RogueWorldProjection::Up()));
    }
}

enum class ERogueMinimapKind : uint8 { Experience, Gear, Heart, Magnet, OdynLightning, Shrine, Treasure, Trial };

struct PROJECTROGUE_API FRogueMinimapMarker
{
    ERogueMinimapKind Kind=ERogueMinimapKind::Experience;
    FVector WorldPosition=FVector::ZeroVector;
    int32 Count=1;
    int64 Amount=0;
    ERogueRarity Rarity=ERogueRarity::Common;
    bool bConsumed=false;
    bool bAvailable=true;
    bool bActive=false;
};

struct PROJECTROGUE_API FRogueMinimapQueryStats
{
    int32 CellsVisited=0;
    int32 ActorsVisited=0;
    bool bTruncated=false;
};

/** Incremental logical density: querying never scans the unbounded drop ledger. */
struct FRogueMinimapDensity
{
    static constexpr double CellSize=400.0;
    struct FCell
    {
        FVector PositionSum=FVector::ZeroVector;
        int64 Amount=0;
        int32 Count=0;
        int32 Rarities[5]={0,0,0,0,0};
    };
    TMap<FIntPoint,FCell> Cells;
    static FIntPoint Key(FVector Position)
    { return FIntPoint(FMath::FloorToInt(Position.X/CellSize),FMath::FloorToInt(Position.Y/CellSize)); }
    void Adjust(FVector Position,int64 Amount,ERogueRarity Rarity,int32 Direction)
    {
        const FIntPoint CellKey=Key(Position);
        FCell& Cell=Cells.FindOrAdd(CellKey);
        Cell.PositionSum+=Position*Direction; Cell.Amount+=int64(Amount)*Direction; Cell.Count+=Direction;
        Cell.Rarities[FMath::Clamp(int32(Rarity),0,4)]+=Direction;
        if (Cell.Count<=0) Cells.Remove(CellKey);
    }
};
