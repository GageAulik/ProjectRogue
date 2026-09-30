#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RogueCombatTypes.h"
#include "RogueSummonDirector.generated.h"

class ARogueSummon;
class ARogueGameMode;

/** Maintained formations and short-lived bursts share one dynamically growing reusable actor pool. */
UCLASS(ClassGroup=(Rogue))
class PROJECTROGUE_API URogueSummonDirector : public UActorComponent
{
    GENERATED_BODY()
public:
    URogueSummonDirector();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    void SetBaseCapacity(int32 Capacity);
    void Maintain(FName SourceId, const FRogueSummonRequest& Request, int32 DesiredCount);
    void RemoveFormation(FName SourceId);
    int32 SummonBurst(const FRogueSummonRequest& Request, int32 Count);
    void Reset();
    FRogueSummonSnapshot GetSnapshot() const;
    ARogueSummon* FindNearestAlly(const FVector& Position, float Range) const;
    const TArray<TObjectPtr<ARogueSummon>>& GetPool() const { return Pool; }
    /** Compatibility diagnostic: there is no summon admission limit, so this is the current active count. */
    int32 GetCapacity() const;
    /** Compatibility diagnostic for old callers. Wolves are no longer limited. */
    int32 GetWolfLimit() const;
    bool ReserveNavigationUpdate();
    FVector GetFormationHome(int32 Slot) const;
    bool FindClearFormationPosition(int32 Slot,const ARogueSummon* Ignore,FVector& OutPosition) const;
private:
    struct FFormation
    {
        FRogueSummonRequest Request;
        int32 DesiredCount = 0;
        TArray<TWeakObjectPtr<ARogueSummon>> Members;
        TArray<float> ReformDelays;
    };
    struct FPendingBurst
    {
        FRogueSummonRequest Request;
        int32 Remaining = 0;
    };
    TMap<FName, FFormation> Formations;
    TSet<TWeakObjectPtr<ARogueSummon>> FormationMembers;
    TArray<FPendingBurst> PendingBursts;
    UPROPERTY() TArray<TObjectPtr<ARogueSummon>> Pool;
    float ReplenishRemaining = 0.f;
    int32 NavigationBudget = 2;
    int32 FormationSpawnCursor = 0;
    int32 BurstSpawnCursor = 0;
    mutable uint64 PlacementSearchSerial = 0;
    ARogueGameMode* GetMode() const;
    ARogueSummon* SpawnOne(const FRogueSummonRequest& Request);
    bool IsFormationMember(ARogueSummon* Ally) const;
    void UpdateFormationLifecycle(float DeltaTime);
    void SpawnReadyFormationMembers(int32 SpawnBudget);
    void DrainBurstQueue(int32 SpawnBudget);
};
