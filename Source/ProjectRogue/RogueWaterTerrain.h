#pragma once

#include "CoreMinimal.h"

/** Logical-world river geometry shared by drawing, collision and bridge navigation. */
namespace RogueWaterTerrain
{
    constexpr double HalfWidth=140.;
    constexpr double BridgeHalfWidth=120.;
    bool HasRiver(int32 Column,int32 Seed);
    double RiverOffset(int32 Column,int32 Seed);
    bool IsBlocked(FVector Position,float Radius,int32 Seed);
    bool IsSegmentClear(FVector From,FVector To,float Radius,int32 Seed);
    FVector NearestLand(FVector Position,float Radius,int32 Seed);
    FVector ResolveSegment(FVector From,FVector To,float Radius,int32 Seed);
    FVector SteeringTarget(FVector From,FVector Goal,float Radius,int32 Seed);
}
