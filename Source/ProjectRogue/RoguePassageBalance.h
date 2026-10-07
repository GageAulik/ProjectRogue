#pragma once

#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

// Independent audit switches are absent from packaged gameplay. They let the
// same executable measure power-only, health-only and combined changes.
namespace RoguePassageBalance
{
inline bool LegacyPowers()
{
#if WITH_DEV_AUTOMATION_TESTS
    static const bool Legacy=FParse::Param(FCommandLine::Get(),TEXT("RogueLegacyPowerBalance"));
    return Legacy;
#else
    return false;
#endif
}
inline bool LegacyHealth()
{
#if WITH_DEV_AUTOMATION_TESTS
    static const bool Legacy=FParse::Param(FCommandLine::Get(),TEXT("RogueLegacyEnemyHealth"));
    return Legacy;
#else
    return false;
#endif
}
inline bool DominantFamily(FName Parent)
{return Parent==TEXT("BirdSwarm")||Parent==TEXT("StoneWard");}
inline float FamilyDamage(FName Parent)
{
    if(LegacyPowers())return 1.f;
    return Parent==TEXT("BirdSwarm")?.8f:Parent==TEXT("StoneWard")?.75f:1.f;
}
inline double PurchaseTempo(FName Parent)
{return !LegacyPowers()&&DominantFamily(Parent)?.09:.18;}
inline float HealthGrowth(FName Map,float Progress)
{
    if(LegacyHealth())return 1.f;
    // Gentle opening; late cohorts become tougher without changing their
    // movement, attacks, rewards or the health of an already living enemy.
    const float Late=Map==TEXT("MourningCauseway")?1.2f:Map==TEXT("AshenDunes")?.85f:.6f;
    const float P=FMath::Clamp(Progress,0.f,1.f);
    const float CausewayHealth=Map==TEXT("MourningCauseway")?1.f+.2f*P*P*(3.f-2.f*P):1.f;
    return (1.f+Late*FMath::Pow(P,1.5f))*CausewayHealth;
}
}
