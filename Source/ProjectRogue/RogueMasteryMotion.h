#pragma once
#include "CoreMinimal.h"

/** Gameplay clocks and geometry shared by mastery delivery and its tests. */
namespace RogueMasteryMotion
{
    constexpr float BloomSeedTime=.35f;
    constexpr float BloomLifetime=4.f;
    constexpr float BloomTickInterval=.5f;
    constexpr float IceWarningTime=.45f;
    constexpr float IceStepTime=.16f;
    constexpr int32 IceClusters=3;
    constexpr float SearingHeatTime=4.f;
    constexpr float SearingMaximumBonus=.5f;

    inline float BloomRadiusScale(float LivingAge,float Lifetime,float GrowthDuration)
    {
        if(LivingAge<0.f||LivingAge>=Lifetime)return 0.f;
        const float Growth=FMath::Lerp(.2f,1.f,FMath::Clamp(LivingAge/FMath::Max(.05f,GrowthDuration),0.f,1.f));
        const float Wither=FMath::Clamp((Lifetime-LivingAge)/.6f,0.f,1.f);
        return Growth*Wither;
    }
    inline float AdvanceHeat(float Heat,float Dt,float GrowthBonus)
    {
        return FMath::Clamp(Heat+FMath::Max(0.f,Dt)*(1.f+FMath::Max(0.f,GrowthBonus))/SearingHeatTime,0.f,1.f);
    }
    inline float HeatDamageMultiplier(float Heat)
    {
        return 1.f+SearingMaximumBonus*FMath::Clamp(Heat,0.f,1.f);
    }
    inline float IceReleaseTime(int32 Cluster) { return IceWarningTime+IceStepTime*Cluster; }
    inline bool FrontTouches(float Distance,float TargetRadius,float PreviousFront,float Front,float Thickness)
    {
        return Front>0.f&&Distance<=Front+TargetRadius&&Distance>=FMath::Max(0.f,PreviousFront-Thickness)-TargetRadius;
    }
}
