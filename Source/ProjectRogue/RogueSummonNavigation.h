#pragma once
#include "CoreMinimal.h"

/** Bounded local routing for circular terrain blockers; no global navmesh or actor movement. */
namespace RogueSummonNavigation
{
    PROJECTROGUE_API bool ClearSegment(const FVector& From,const FVector& To,float Radius,const UObject* Context,bool bBlockWater=true);
    PROJECTROGUE_API bool FindRoute(const FVector& From,const FVector& To,
        TFunctionRef<bool(const FVector&,const FVector&)> Clear,TArray<FVector>& OutRoute);
}
