#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RoguePowerScrolls.generated.h"

class ARogueGameMode;
class ARogueArena;
class ARoguePickup;

enum class ERoguePowerScrollState : uint8 { Planned, PendingDrop, Available, Reserved, Consumed };

struct FRoguePowerScrollMarker
{
    int64 Id=0;
    FVector Position=FVector::ZeroVector;
    bool bExploration=false;
};

// Six run rewards are durable records; nearby pickup actors are only their presentation.
// Actor unloading, delayed placement, and an interrupted draft cannot spend a reward.
UCLASS()
class PROJECTROGUE_API URoguePowerScrolls : public UObject
{
    GENERATED_BODY()
public:
    static constexpr int32 ExplorationCount=2;
    static constexpr int32 EncounterCount=4;
    static constexpr int32 RewardCount=ExplorationCount+EncounterCount;
    static constexpr float CollectionDistance=58.f;
    static constexpr float GroundRadius=30.f;
    void Initialize(ARogueGameMode* InMode);
    void StartRun();
    void Reset();
    void Tick(float DeltaSeconds);
    void RefreshPresentation();
    void ApplyWorldOffset(const FVector& Offset,bool bWorldShift);
    int64 GetExplorationRewardId(int32 Index) const;
    int64 GetEncounterRewardId(int32 Index) const;
    bool AwardEncounterReward(int32 Index,const FVector& DeathPosition);
    bool IsEncounterDefeated(int32 Index) const;
    int32 GetDefeatedEncounterCount() const;
    bool Reserve(int64 Id,ARoguePickup* Collector=nullptr);
    bool Commit(int64 Id);
    bool Cancel(int64 Id);
    bool IsReserved(int64 Id) const;
    bool IsConsumed(int64 Id) const;
    bool IsAvailable(int64 Id) const;
    int32 GetCollectedCount() const;
    int32 GetRemainingOpportunityCount() const;
    int32 GetRecordCount() const { return Records.Num(); }
    int32 GetActiveActorCount() const;
    ARoguePickup* GetActor(int64 Id) const;
    FVector GetLogicalPosition(int64 Id) const;
    FVector GetLocalPosition(int64 Id) const;
    void GetMarkers(TArray<FRoguePowerScrollMarker>& Out) const;
    bool GetExplorationRoute(int32 Index,TArray<FVector>& OutLocalPoints) const;
    // Checks the actual walkable segment, including river crossings and loaded props.
    bool IsGroundSegmentClear(FVector From,FVector To) const;
private:
    struct FRecord
    {
        int64 Id=0;
        ERoguePowerScrollState State=ERoguePowerScrollState::Planned;
        FVector LogicalPosition=FVector::ZeroVector;
        bool bExploration=false,bEncounterDefeated=false,bAwaitingDeparture=false;
        TWeakObjectPtr<ARoguePickup> Actor;
        TArray<FVector> LogicalRoute;
    };
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    UPROPERTY() TObjectPtr<ARogueArena> Arena;
    TArray<FRecord> Records;
    int64 NextId=1;
    float RefreshCountdown=0.f;
    FVector EngineOriginOffset=FVector::ZeroVector;
    FVector ToLogical(const FVector& Local) const;
    FVector ToLocal(const FVector& Logical) const;
    FRecord* Find(int64 Id);
    const FRecord* Find(int64 Id) const;
    bool PlaceEncounterDrop(FRecord& Record);
    bool ConnectsToOpenLane(FVector Position) const;
};
