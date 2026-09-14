#pragma once

#include "CoreMinimal.h"

enum class ERogueEnemyFormationRole : uint8 { None, ShieldWall, ShieldRing, WallArcher, BatSpiral, HoundPack };
enum class ERogueEnemyFormationPhase : uint8 { None, Arrival, Active, Departure, Released };
enum class ERogueHoundPhase : uint8 { Approach, Orbit, Telegraph, Lunge, Recovery };

/** Each actor retains its original slot; casualties never renumber the surviving members. */
struct PROJECTROGUE_API FRogueEnemyFormationSnapshot
{
    ERogueEnemyFormationRole Role=ERogueEnemyFormationRole::None;
    ERogueEnemyFormationPhase Phase=ERogueEnemyFormationPhase::None;
    FVector Anchor=FVector::ZeroVector,SpawnAnchor=FVector::ZeroVector,Forward=FVector::ForwardVector,Target=FVector::ZeroVector;
    // Unit steering direction, independent of world origin and player displacement.
    FVector FlightDirection=FVector::ZeroVector;
    int32 GroupId=0,Slot=0,MemberCount=1;
    float InitialRadius=800.f,Radius=800.f,Angle=0.f,Age=0.f,Rotation=1.f,PhaseOffset=0.f;
    float DepartureAge=-1.f,DepartureRadius=0.f;
    bool bActive=false;
};

namespace RogueEnemyFormations
{
    PROJECTROGUE_API float RingInitialRadius(float ViewWidth,float Aspect=16.f/9.f);
    PROJECTROGUE_API bool RingFootprintOutsideView(FVector RelativePosition,float ViewWidth,float Aspect=16.f/9.f);
    PROJECTROGUE_API float ViewAspect(const UObject* WorldContext);
    PROJECTROGUE_API int32 RingMemberCount(float ViewWidth,float BodyRadius=30.f);
    PROJECTROGUE_API float RingMinimumRadius(int32 MemberCount,float BodyRadius);
    PROJECTROGUE_API FVector TargetAt(const FRogueEnemyFormationSnapshot& Formation,float Age,float BodyRadius);
    PROJECTROGUE_API ERogueEnemyFormationPhase PhaseAt(ERogueEnemyFormationRole Role,float Age);
    PROJECTROGUE_API bool BlocksFlight(FName PropKind);
}
