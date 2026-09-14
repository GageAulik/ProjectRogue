#pragma once
#include "CoreMinimal.h"

/** Authored Warden volleys. Directions include difficulty bolts and the escape cutout. */
namespace RogueWardenPatterns
{
    constexpr int32 Seals=0, Tithe=1, Wake=2, Spiral=3, AimedBurst=4;
    constexpr float PassageHalfAngle=32.f;
    struct FVolley
    {
        TArray<FVector> Directions;
        float Speed=340.f;
    };
    PROJECTROGUE_API int32 AttackForBeat(int32 Phase,int32 Beat);
    PROJECTROGUE_API int32 VolleyCount(int32 Attack,int32 Phase);
    PROJECTROGUE_API float WarningDuration(int32 Attack,int32 Phase,int32 Volley);
    PROJECTROGUE_API FVolley BuildVolley(int32 Attack,int32 Phase,int32 Volley,
        FVector CommittedAim,FVector PassageAim,int32 ExtraProjectiles);
    PROJECTROGUE_API FVector FindPassagePoint(FVector Origin,FVector Player,float MoveBudget,
        TFunctionRef<bool(const FVector&,const FVector&)> CanWalk);
}
