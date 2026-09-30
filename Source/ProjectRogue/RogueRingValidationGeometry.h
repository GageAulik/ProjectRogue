#pragma once
#include "CoreMinimal.h"
#include "RogueArena.h"
#include "RogueEnemyFormations.h"
#include "HAL/PlatformTime.h"

namespace RogueRingValidation
{
// Isolated geometry fixtures keep one world snapshot while pumping the same
// resumable slices as production. Failed candidates terminate immediately;
// there is no native-only synchronous planner or unbounded drain.
template<typename Attempt> auto FinishPending(ARogueGameMode* Mode,Attempt Try,int32 Opportunity=INDEX_NONE,double* MaximumSliceMs=nullptr)
{
    decltype(Try()) Result{};
    for(int32 Slice=0;Slice<4096;++Slice)
    {
        const double Start=FPlatformTime::Seconds();Result=Try();
        if(MaximumSliceMs)*MaximumSliceMs=FMath::Max(*MaximumSliceMs,(FPlatformTime::Seconds()-Start)*1000.);
        if(!RogueEnemyFormations::IsTerrainRingPlanPending(Mode,Opportunity))return Result;
    }
    return Result; // The fixture's required successful result fails if work never finishes.
}

// Independently cross every admitted scenery detour with the real player body.
// A planner coverage verdict alone must never excuse a traversable opening.
inline bool ClosedLink(const UObject* WorldContext,FVector A,FVector B,float BodyRadius)
{
    if(!RogueEnemyFormations::IsRingLinkSealed(WorldContext,A,B,BodyRadius))return false;
    const float Distance=FVector::Dist2D(A,B);
    if(Distance<=2.f*BodyRadius+24.1f)return true;
    if(Distance>2.f*(2.f*BodyRadius+24.f)+.1f)return false;
    const FVector Along=(B-A).GetSafeNormal2D(),Normal(-Along.Y,Along.X,0.f);
    const int32 Steps=FMath::CeilToInt(Distance/3.f);
    for(int32 Step=0;Step<=Steps;++Step)
    {
        const FVector At=FMath::Lerp(A,B,float(Step)/Steps),From=At-Normal*160.f,To=At+Normal*160.f;
        const bool ShieldBlocks=!RogueEnemyFormations::StopBeforeCircle(From,To,A,BodyRadius+24.f).Equals(To,.01f)||
            !RogueEnemyFormations::StopBeforeCircle(From,To,B,BodyRadius+24.f).Equals(To,.01f);
        if(!ShieldBlocks&&ARogueArena::ResolveMovement(From,To,24.f,WorldContext).Equals(To,.01f))return false;
    }
    return true;
}
}
