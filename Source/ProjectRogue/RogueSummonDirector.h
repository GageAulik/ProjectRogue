#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RogueCombatTypes.h"
#include "RogueSummonDirector.generated.h"

class ARogueSummon;
class ARogueGameMode;

/** Maintained formations and short-lived bursts share one bounded actor pool. */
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
    int32 GetCapacity() const;
    int32 GetWolfLimit() const;
    bool ReserveNavigationUpdate();
    bool FindClearFormationPosition(int32 Slot,const ARogueSummon* Ignore,FVector& OutPosition) const;
private:
    struct FFormation { FRogueSummonRequest Request; int32 DesiredCount = 0; };
    TMap<FName, FFormation> Formations;
    UPROPERTY() TArray<TObjectPtr<ARogueSummon>> Pool;
    int32 BaseCapacity = 8;
    float ReplenishRemaining = 0.f;
    int32 NavigationBudget = 2;
    ARogueGameMode* GetMode() const;
    ARogueSummon* SpawnOne(const FRogueSummonRequest& Request);
};
