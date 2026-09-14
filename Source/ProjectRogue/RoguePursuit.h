#pragma once

#include "CoreMinimal.h"

class ARogueEnemy;
class ARogueGameMode;
class ARogueHero;

struct PROJECTROGUE_API FRoguePursuitSnapshot
{
    int32 Reentries = 0;
    int32 BossReentries = 0;
    int32 PlacementRetries = 0;
    int32 TrackedActors = 0;
    int32 LastBatchSize = 0;
    bool bSustainedTravel = false;
    FVector Heading = FVector::ZeroVector;
};

/** Run-local bookkeeping only: the original actors remain authoritative. */
struct PROJECTROGUE_API FRoguePursuit
{
    static constexpr float ReentryCooldown = 12.f;
    static constexpr float BatchInterval = .75f;
    static constexpr int32 MaximumBatch = 3;
    void Reset();
    void ApplyWorldOffset(FVector Offset);
    void Tick(ARogueGameMode* Mode, float DeltaSeconds);
    FRoguePursuitSnapshot GetSnapshot() const;
    static bool IsOutsideView(const ARogueHero* Hero, FVector Position, float Padding);
private:
    friend class FRoguePursuitTest;
    struct FSample { FVector Position; float Time; };
    struct FActorState { float EligibleAt = 0.f; };
    TArray<FSample> History;
    TMap<TWeakObjectPtr<ARogueEnemy>,FActorState> Actors;
    float Clock = 0.f;
    float ObserveRemaining = 0.f;
    float BatchRemaining = 0.f;
    FVector LastPosition = FVector::ZeroVector;
    bool bHasPosition = false;
    FRoguePursuitSnapshot Snapshot;
    void Observe(FVector Position,float DeltaSeconds,float ViewWidth);
    bool FindPlacement(ARogueGameMode* Mode,ARogueEnemy* Enemy,int32 Lane,FVector& Result) const;
};
