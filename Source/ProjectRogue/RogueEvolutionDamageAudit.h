#pragma once

#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "RogueDamage.h"

class ARogueEnemy;

// Observation only: excluded from Shipping, never changes damage or hit routing.
namespace RogueEvolutionDamageAudit
{
struct FEvent
{
    const ARogueEnemy* Enemy=nullptr;
    FName SourceId,SecondarySource;
    double ResolvedDamage=0.,ActualHpLost=0.,ShieldLost=0.,Overkill=0.;
    float SecondaryFraction=0.f;
    ERogueDamageType Type=ERogueDamageType::Physical;
    ERogueDamageDelivery Delivery=ERogueDamageDelivery::None;
    bool bKilled=false,bCritical=false;
};
inline TFunction<void(const FEvent&)> Observer;
}
#endif
