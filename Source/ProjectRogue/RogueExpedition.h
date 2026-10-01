#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RogueTypes.h"
#include "RogueWorldInteraction.h"
#include "RogueMinimap.h"
#include "RogueHealingBalance.h"
#include "RogueExpedition.generated.h"

class ARogueGameMode;
class ARogueArena;
class ARoguePickup;
class ARogueEnemy;

enum class ERogueEncounterState : uint8 { Active, Completed, Abandoned };

/** Counters measure actual bounded consolidation/presentation work, not a wall-clock estimate. */
struct FRogueExperienceDiagnostics
{
    int64 Merges=0,CandidateChecks=0,Searches=0,RejectedAmounts=0;
    int32 MaxCandidateChecksPerSearch=0,MaxSeedsPerRefresh=0;
    int32 ActorsCreated=0,ActorsReused=0,ActorsReleased=0;
};

/** Run-local logical records survive terrain unloading; actor presentation stays bounded. */
UCLASS()
class PROJECTROGUE_API URogueExpedition : public UObject
{
    GENERATED_BODY()
public:
    void Initialize(ARogueGameMode* InMode);
    void Reset();
    void StartScarcityObjective();
    void ApplyScarcityWorldOffset(const FVector& Offset,bool bWorldShift);
    bool GetScarcityMarker(FVector& OutPosition) const;
    bool GetScarcityRoute(TArray<FVector>& OutLocalPoints) const;
    bool IsScarcityObjectiveClaimed() const { return ScarcityChoice!=INDEX_NONE; }
    int32 GetScarcityObjectiveChoice() const { return ScarcityChoice; }
    FVector GetScarcityObjectivePosition() const;
    FVector GetScarcityObjectiveLogicalPosition() const { return ScarcityLogicalPosition; }
    ARogueWorldInteractable* GetScarcityObjectiveActor() const;
    static constexpr float ScarcityRegeneration=1.f;
    static constexpr float ScarcityMaxLife=20.f;
    static constexpr int64 ScarcityMarkerId=-1;
    void Tick(float DeltaSeconds);
    int64 SpawnExperience(const FVector& Position, int64 Amount,bool bProtectFromConsolidation=false);
    bool CollectExperience(int64 Id);
    bool AttractExperience(int64 Id);
    bool IsExperiencePending(int64 Id) const { return ExperienceRecords.Contains(Id); }
    int32 ActivateMagnet();
    int64 GetOutstandingExperience() const;
    int32 GetExperienceRecordCount() const { return ExperienceRecords.Num(); }
    int32 GetActiveShardCount() const;
    int32 GetMagnetPendingCount() const;
    int64 GetCollectedShardCount() const { return CollectedShards; }
    const FRogueExperienceDiagnostics& GetExperienceDiagnostics() const { return ExperienceDiagnostics; }
#if WITH_DEV_AUTOMATION_TESTS
    // Development-only comparison: the disabled case keeps this same ledger,
    // renderer/pool and workload but skips compaction. Never a shipping option.
    void SetExperienceConsolidationEnabledForAudit(bool bEnabled) { bExperienceConsolidationEnabledForAudit=bEnabled; }
    void RefreshExperienceForAudit() { RefreshExperience(); }
#endif
    static constexpr int32 ExperienceMergeCandidateBudget=64;
    static constexpr int32 ExperienceMergeSeedBudget=32;
    int32 GetUsedSiteCount() const { return UsedSites.Num(); }
    int32 GetCompletedEncounterCount() const;
    int32 GetActiveSiteCount() const { return Sites.Num(); }
    FString GetInteractionPrompt() const;
    bool GetFocusedInteraction(FRogueInteractionPrompt& Out) const;
    ARogueWorldInteractable* GetFocusedSite() const;
    void RefreshInteractionFocus();
    FString GetInteractionTitle() const;
    TArray<FRogueWorldChoice> GetChoices() const;
    void Interact();
    void Choose(int32 ChoiceId);
    void Cancel();
    bool HasChoice() const;
    void ApplyBonuses(FRogueStats& Stats) const;
    int32 GetFruitChoicesTaken() const { return FruitPicked+FruitResisted; }
    int32 GetFruitPickedCount() const { return FruitPicked; }
    int32 GetFruitResistedCount() const { return FruitResisted; }
    static constexpr float FruitHealthCost=RogueHealingBalance::WorldSacrificeLife;
    static constexpr float FruitMaxHealthReward=20.f;
    static constexpr int32 FruitLevelReward=1;
    float ModifyIncomingDamage(float Damage) const;
    float GetBlessingRemaining(int32 ChoiceId) const;
    TArray<FString> GetBlessingDetails() const;
    FString GetBlessingText() const;
    void RefreshPresentation();
    static bool DescribeSite(FIntPoint Key, ERogueWorldSite& Kind, FVector& RelativePosition);
    bool DescribeCurrentSite(FIntPoint Key, ERogueWorldSite& Kind, FVector& RelativePosition) const;
    static bool IsTrial(ERogueWorldSite Kind) { return (Kind >= ERogueWorldSite::TempleTrial && Kind <= ERogueWorldSite::RelicGuardian) || Kind==ERogueWorldSite::DuneTreasury || Kind==ERogueWorldSite::DuneVault || Kind==ERogueWorldSite::CausewayGuardian; }
    int32 GetCausewayBrazierCount() const;
    int32 GetCausewayAlcoveCount() const;
    bool IsCausewayGuardianComplete() const;
    int32 GetDunesObeliskCount() const { return DunesObelisks; }
    bool IsDunesVaultUnlocked() const { return DunesObelisks>=3; }
    FString GetObjectiveText() const;
    float GetObjectiveProgress() const;
    bool HasActiveEncounter() const;
    bool IsEncounterEnemy(const ARogueEnemy* Enemy) const;
    void EnemyDefeated(ARogueEnemy* Enemy);
    bool CollectEquipment(int64 Id);
    void SecureVictoryRewards();
    void CollectEarnedEquipment();
    int32 GetPendingRewardCount() const;
    bool GetEncounterState(FIntPoint Id, ERogueEncounterState& OutState) const;
    FRogueMinimapQueryStats QueryMinimap(const FVector& LocalCenter,float Radius,TArray<FRogueMinimapMarker>& OutMarkers,int32 MaxMarkers=160) const;
    void RegisterEquipmentPickup(ARoguePickup* Pickup);
    void UpdateRarePickupMarker(ARoguePickup* Pickup);
    void RemoveRarePickupMarker(ARoguePickup* Pickup);
private:
    friend class FRogueFinalSurgeTest;
    friend class FRogueShieldRingScheduleTest;
    friend class FRogueHostDensityTest;
    friend class FRogueWayfarerMinimapTest;
    friend class FRogueOdynLightningTest;
    friend class FRogueShrineRewardsTest;
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    UPROPERTY() TObjectPtr<ARogueArena> Arena;
    struct FExperienceRecord
    {
        FVector LogicalPosition = FVector::ZeroVector;
        int64 Id=0,Amount=1,SourceShards=1;
        int32 ScanIndex=INDEX_NONE;
        bool bMagnetClaimed = false;
        bool bProtected=false,bNearby=false;
        TWeakObjectPtr<ARoguePickup> Actor;
    };
    TMap<int64, FExperienceRecord> ExperienceRecords;
    TMap<FIntPoint,TSet<int64>> ExperienceCells;
    TArray<int64> ExperienceScanIds;
    TArray<TWeakObjectPtr<ARoguePickup>> ExperienceActorPool;
    int32 ExperienceScanCursor=0,NearbyExperienceCount=0;
    FVector ExperienceNeighborhoodCenter=FVector::ZeroVector;
    bool bExperienceNeighborhoodKnown=false;
    int64 OutstandingExperience=0;
    FRogueExperienceDiagnostics ExperienceDiagnostics;
#if WITH_DEV_AUTOMATION_TESTS
    bool bExperienceConsolidationEnabledForAudit=true;
#endif
    FRogueMinimapDensity ExperienceDensity;
    FRogueMinimapDensity EquipmentDensity;
    TMap<FIntPoint,TSet<TWeakObjectPtr<ARoguePickup>>> RarePickupCells;
    TMap<TWeakObjectPtr<ARoguePickup>,FIntPoint> RarePickupKeys;
    TMap<FIntPoint, TWeakObjectPtr<ARogueWorldInteractable>> Sites;
    TSet<FIntPoint> UsedSites;
    struct FEquipmentRecord
    {
        FVector LogicalPosition = FVector::ZeroVector;
        FRogueItem Item;
        bool bSecureOnVictory=true;
        TWeakObjectPtr<ARoguePickup> Actor;
    };
    struct FEncounter
    {
        ERogueWorldSite Kind = ERogueWorldSite::TempleTrial;
        ERogueEncounterState State = ERogueEncounterState::Active;
        FVector LogicalCenter = FVector::ZeroVector;
        float Elapsed = 0.f;
        float OutsideTime = 0.f;
        float WaveCountdown = 0.f;
        int32 Spawned = 0;
        int32 Defeated = 0;
        int32 Target = 1;
        TArray<TWeakObjectPtr<ARogueEnemy>> Guardians;
    };
    TMap<FIntPoint, FEncounter> Encounters;
    TMap<int64, FEquipmentRecord> EquipmentRecords;
    FIntPoint ActiveEncounterId = FIntPoint::ZeroValue;
    int64 NextEquipmentId = 1;
    TWeakObjectPtr<ARogueWorldInteractable> FocusedSite;
    TWeakObjectPtr<ARogueWorldInteractable> SelectedSite;
    int64 NextExperienceId = 1;
    int64 CollectedShards = 0;
    float PresentationCountdown = 0.f;
    TMap<int32,float> Blessings;
    float FruitMaxHealth=0.f;
    int32 FruitPicked=0,FruitResisted=0;
    int32 DunesObelisks=0;
    float DunesOracleMaxLife=0.f,DunesOraclePickup=0.f;
    bool bScarcityObjectiveStarted=false,bScarcityObjectivePlaced=false;
    int32 ScarcityChoice=INDEX_NONE;
    FVector ScarcityLogicalPosition=FVector::ZeroVector,ScarcitySpawnLogical=FVector::ZeroVector,ScarcityEngineOffset=FVector::ZeroVector;
    TArray<FVector> ScarcityLogicalRoute;
    TWeakObjectPtr<ARogueWorldInteractable> ScarcityActor;
    void ResetScarcityObjective();
    bool PlaceScarcityObjective();
    void RefreshScarcityObjective();
    void TickScarcityObjective(float DeltaSeconds);
    void ApplyScarcityChoice(int32 ChoiceId);
    FVector ScarcityToLogical(const FVector& Position) const;
    FVector ScarcityToLocal(const FVector& Position) const;
    TArray<FRogueWorldChoice> GetShrineChoices(FIntPoint Key) const;
    TArray<FRogueWorldChoice> GetCausewayChoices(ERogueWorldSite Kind) const;
    void ApplyCausewayChoice(FIntPoint Id,ERogueWorldSite Kind,FVector Position);
    void ApplyShrineChoice(int32 ChoiceId);
    FVector ToLogical(const FVector& Position) const;
    FVector ToLocal(const FVector& Position) const;
    void RefreshExperience();
    bool TryConsolidateExperience(int64 SurvivorId);
    bool CanConsolidateExperience(const FExperienceRecord& Record) const;
    void RemoveExperienceCell(const FExperienceRecord& Record);
    void RemoveExperienceIndex(const FExperienceRecord& Record);
    void ReleaseExperienceActor(FExperienceRecord& Record);
    ARoguePickup* AcquireExperienceActor();
    void RefreshSites();
    void UpdateFocus();
    bool CanFocusSite(const ARogueWorldInteractable* Site) const;
    void BeginEncounter(FIntPoint Id, ERogueWorldSite Kind, const FVector& Position);
    void TickEncounter(float DeltaSeconds);
    void FinishEncounter(bool bSuccess);
    void RefreshEquipment();
    void StoreEquipment(const FVector& Position, const FRogueItem& Item);
    void UpdateExperiencePosition(FExperienceRecord& Record,const FVector& LogicalPosition);
    void UpdateEquipmentPosition(FEquipmentRecord& Record,const FVector& LogicalPosition);
};
