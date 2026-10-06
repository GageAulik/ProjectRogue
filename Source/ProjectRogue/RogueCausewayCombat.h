#pragma once

#include "CoreMinimal.h"

struct FRogueEnemySpec;
class ARogueEnemy;

enum class ERogueCausewayShape:uint8 { Circle,Lane,Cone,Ring,Capsule };

/** Captured player-center geometry shared by warnings and resolved attacks. */
struct FRogueCausewayFootprint
{
    ERogueCausewayShape Shape=ERogueCausewayShape::Circle;
    FVector A=FVector::ZeroVector,B=FVector::ZeroVector;
    float Radius=0.f,InnerRadius=0.f,HalfAngle=0.f;
    bool bProjectile=false;
    bool bNonDamaging=false;
    bool bRequiresConstruct=false;
    TWeakObjectPtr<ARogueEnemy> Construct;
    int32 ProjectileGroup=INDEX_NONE;
};

struct FRogueCausewayShot
{
    FVector Origin=FVector::ZeroVector,Aim=FVector::ForwardVector;
    float Bend=0.f;
};

namespace RogueCausewayCombat
{
    FName Name(int32 Kind);
    FRogueEnemySpec Archetype(int32 Kind);
    bool Contains(const FRogueCausewayFootprint& Footprint,const FVector& Point);
    constexpr int32 FirstKind=25,LastKind=41;
    constexpr int32 MaximumLivingAdds=6,MaximumSummonsPerCaster=12;
    constexpr float IdolBlastRadius=420.f,IdolCommitRange=230.f;
    constexpr float IdolWindup=1.f,IdolImpactDuration=.3f,IdolRecovery=.65f;
    constexpr float IdolDamageScale=2.2f;
}
