#pragma once

#include "CoreMinimal.h"

// Append-only expedition identities. Map tuning is applied once at spawn.
namespace RogueMaps
{
    inline FName Shores() { return TEXT("ShoresOfStyx"); }
    inline FName Dunes() { return TEXT("AshenDunes"); }
    inline FName Causeway() { return TEXT("MourningCauseway"); }
    inline bool IsDunes(FName Id) { return Id==Dunes(); }
    inline bool IsCauseway(FName Id) { return Id==Causeway(); }
    inline float Duration(FName Id) { return IsCauseway(Id)?1800.f:IsDunes(Id)?1200.f:900.f; }
    // Separate from the six acquisition Scrolls; future chapters can set their own allowance.
    inline int32 EvolutionOpportunities(FName Id) { return IsCauseway(Id)?2:Id==Shores()||Id==Dunes()?1:0; }
    inline float OrdinaryHealth(float Progress) { return FMath::Lerp(1.25f,1.60f,FMath::Clamp(Progress,0.f,1.f)); }
    inline float Density(float Seconds) { return FMath::Lerp(1.f,1.15f,FMath::Clamp((Seconds-60.f)/120.f,0.f,1.f)); }
    // Real-clock, run-local pressure. The first fifteen minutes are unchanged;
    // a short entry ramp avoids dropping a doubled crowd on the clock boundary.
    inline float DunesLateDensityMultiplier(float Seconds)
    {
        const auto Ramp=[](float T,float Start,float End,float A,float B)
        {const float X=FMath::Clamp((T-Start)/(End-Start),0.f,1.f);return FMath::Lerp(A,B,X*X*(3.f-2.f*X));};
        if(Seconds<=900.f)return 1.f;
        if(Seconds<930.f)return Ramp(Seconds,900.f,930.f,1.f,2.f);
        if(Seconds<1020.f)return Ramp(Seconds,930.f,1020.f,2.f,2.5f);
        return Ramp(Seconds,1020.f,1140.f,2.5f,3.f);
    }
    inline float DunesLateVariantChance(float Seconds)
    {
        if(Seconds<900.f)return 0.f;
        return FMath::Lerp(.20f,.40f,FMath::Clamp((Seconds-900.f)/240.f,0.f,1.f));
    }
    inline int32 OrdinaryKind(int32 Kind)
    {
        if(Kind>=15)return Kind;
        switch(Kind) { case 1:case 4:case 13:return 15; case 3:case 9:case 14:return 16;
            case 2:case 7:case 8:case 11:return 17; case 10:return 18; default:return 19; }
    }
    inline int32 ChampionKind(int32 Index) { return Index>=0&&Index<4?20+Index:20; }
}
