#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RogueObolLedger.generated.h"

class ARogueGameMode;
class ARogueArena;
class ARoguePickup;

// Currency belongs to the run, not to its disposable nearby presentation actors.
// Logical positions survive streamed terrain and the arena's local recentering.
UCLASS()
class PROJECTROGUE_API URogueObolLedger : public UObject
{
    GENERATED_BODY()
public:
    void Initialize(ARogueGameMode* InMode);
    void Reset();
    void Tick(float DeltaSeconds);
    int64 Spawn(const FVector& LocalPosition,int32 Amount);
    bool Collect(int64 Id,ARoguePickup* Collector);
    int32 AttractAll();
    void RefreshPresentation();
    void ApplyWorldOffset(const FVector& Offset,bool bWorldShift);
    int64 GetOutstandingAmount() const;
    int32 GetRecordCount() const { return Records.Num(); }
    int32 GetActiveActorCount() const;
    bool IsPending(int64 Id) const { return Records.Contains(Id); }
    ARoguePickup* GetActor(int64 Id) const;
    FVector GetLogicalPosition(int64 Id) const;
    static constexpr float CollectionDistance=38.f;
    static constexpr float CoalesceCellSize=128.f;
private:
    struct FRecord
    {
        FVector LogicalPosition=FVector::ZeroVector;
        int32 Amount=0;
        bool bAttracted=false;
        TWeakObjectPtr<ARoguePickup> Actor;
    };
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    UPROPERTY() TObjectPtr<ARogueArena> Arena;
    TMap<int64,FRecord> Records;
    TMap<FIntPoint,int64> Cells;
    int64 NextId=1;
    float RefreshCountdown=0.f;
    FVector EngineOriginOffset=FVector::ZeroVector;
    FVector ToLogical(const FVector& Local) const;
    FVector ToLocal(const FVector& Logical) const;
    static FIntPoint CellFor(const FVector& Logical);
    void RemoveCell(int64 Id,const FRecord& Record);
};
