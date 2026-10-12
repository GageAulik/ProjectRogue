#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RogueTypes.h"
#include "RogueEnemy.h"
#include "RogueWorldInteraction.h"
#include "RoguePursuit.h"
#include "RogueSanctuaryUpgrades.h"
#include "RogueEnemySeparation.h"
#include "RogueLootScarcity.h"
#include "RogueDescentPool.h"
#include "RogueGameMode.generated.h"

class ARogueHero;
class ARogueEnemy;
class ARoguePickup;
class URogueProgression;
class URogueExpedition;
class URogueDivinity;
class URogueSummonDirector;
class URogueRunReport;
enum class ERogueEncounterFormation : uint8;
class URogueObolLedger;
class URoguePowerScrolls;

UCLASS()
class PROJECTROGUE_API ARogueGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARogueGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift) override;

    UPROPERTY(BlueprintReadOnly) ERoguePhase Phase = ERoguePhase::Preparation;
    UPROPERTY(BlueprintReadOnly) bool bInSanctuary = true;
    UPROPERTY(BlueprintReadOnly) bool bSanctuaryMenuOpen = false;
    UPROPERTY(BlueprintReadOnly) int32 SanctuaryFocus = -1;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ARogueHero> Hero;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<URogueProgression> Progression;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<URogueExpedition> Expedition;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<URogueDivinity> Divinity;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<URogueSummonDirector> Summons;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<URogueRunReport> RunReport;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<URogueObolLedger> Obols;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<URoguePowerScrolls> PowerScrolls;
    bool BeginPowerScrollChoice(int64 RewardId);
    void CancelPowerScrollChoice();
    int64 ActivePowerScrollId=0;
    UPROPERTY(BlueprintReadOnly) bool bRunOverviewOpen = false;
    bool bArtPreview = false;
    // Non-saved opt-out for paired automated baseline measurements only.
    bool bDunesLatePressureEnabled = true;
    bool bCausewayPressureEnabled = true;
    UPROPERTY(BlueprintReadOnly) float RunTime = 0.f;
    UPROPERTY(BlueprintReadOnly) FName SelectedMapId = TEXT("ShoresOfStyx");
    UPROPERTY(BlueprintReadOnly) FName ActiveMapId = TEXT("ShoresOfStyx");
    bool SelectExpedition(FName MapId);
    bool IsExpeditionUnlocked(FName MapId) const;
    FName GetActiveMapId() const { return ActiveMapId; }
    bool IsAshenDunes() const { return ActiveMapId==TEXT("AshenDunes"); }
    bool IsMourningCauseway() const { return ActiveMapId==TEXT("MourningCauseway"); }
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") float RunDuration = 900.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") int32 MaximumEnemies = 360;
    int32 GetEnemyPopulationLimit() const;
    int32 GetOrdinaryEnemyPopulationCount() const;
    int32 GetShieldRingPopulationLimit() const;
    int32 GetAllocatedRingPopulationCount() const;
    int32 GetAllocatedPincerPopulationCount() const;
    int32 SpawnShieldPincer(int32 OpportunityIndex);
    FString GetShieldPincerDeliveryReport() const;
    int32 GetScheduledEncounterPopulationCount(bool bMajor) const;
    int32 GetTimedFormationPopulationLimit() const;
    int32 GetTotalEnemyPopulationLimit() const;
    // Run-only delivery diagnostics, also exposed to the playtest report.
    int32 RingAttempts=0,RingsSpawned=0;
    float RingFirstDueTime=-1.f,RingLastAttemptTime=-1.f,RingLastSpawnTime=-1.f;
    FName RingLastReason=NAME_None;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") int32 MaximumExperiencePickups = 256;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") int32 MaximumObolPickups = 96;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") float EnemyHealthMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float LootChance = RogueLootScarcity::OrdinaryGearChance;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float EliteLootChance = RogueLootScarcity::EliteGearChance;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float ChestGearChance = RogueLootScarcity::ChestGearChance;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float HeartDropChance = RogueLootScarcity::HeartChance;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float MagnetDropChance = RogueLootScarcity::MagnetChance;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float HeartHealingFraction = 0.15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float OdynLightningDropChance = 0.0001f;
    // Indices 0..12 retain the existing roster; 13 is Shield Skeleton and 14 is Whirl Bat.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemies") TArray<FRogueEnemySpec> EnemyArchetypes;
    UPROPERTY(BlueprintReadOnly) int32 Level = 1;
    UPROPERTY(BlueprintReadOnly) int64 Experience = 0;
    UPROPERTY(BlueprintReadOnly) int32 ExperienceForNext = 6;
    UPROPERTY(BlueprintReadOnly) int32 Kills = 0;
    UPROPERTY(BlueprintReadOnly) int32 RunObols = 0;
    UPROPERTY(BlueprintReadOnly) TArray<int32> BoonRanks;
    UPROPERTY(BlueprintReadOnly) TArray<int32> BoonChoices;
    UPROPERTY(BlueprintReadOnly) TArray<ERogueRarity> BoonRarities;
    UPROPERTY(BlueprintReadOnly) TArray<ERogueRarity> BoonChoiceRarities;
    UPROPERTY(BlueprintReadOnly) TArray<FRogueItem> RunLoot;
    UPROPERTY(BlueprintReadOnly) TArray<TObjectPtr<ARogueEnemy>> Enemies;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ARogueEnemy> Boss;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ARogueEnemy> Miniboss;
    bool HasActiveMiniboss() const { return IsValid(Miniboss)&&!Miniboss->bDead; }
    UPROPERTY(BlueprintReadOnly) FString Announcement;
    UPROPERTY(BlueprintReadOnly) float AnnouncementRemaining = 0.f;
    UPROPERTY(BlueprintReadOnly) FGuid RunId;
    UPROPERTY(BlueprintReadOnly) FName RunCharacterId;
    UPROPERTY(BlueprintReadOnly) int64 RunCharacterExperienceEarned = 0;
    UPROPERTY(BlueprintReadOnly) int32 RunCharacterLevelBefore = 1;
    UPROPERTY(BlueprintReadOnly) int32 RunCharacterLevelAfter = 1;
    UPROPERTY(BlueprintReadOnly) int32 RunSeed = 0;
    UPROPERTY(BlueprintReadOnly) bool bVictoryPending = false;
    UPROPERTY(BlueprintReadOnly) float OdynLightningFlashRemaining = 0.f;
    UPROPERTY(BlueprintReadOnly) int32 OdynLightningActivations = 0;
    UPROPERTY(BlueprintReadOnly) int32 LastOdynDefeated = 0;

    UFUNCTION(BlueprintCallable) void StartRun();
    UFUNCTION(BlueprintCallable) void ReturnToPreparation();
    UFUNCTION(BlueprintCallable) void TogglePause();
    UFUNCTION(BlueprintCallable) void ToggleRunOverview();
    UFUNCTION(BlueprintCallable) void ChooseBoon(int32 ChoiceSlot);
    UFUNCTION(BlueprintCallable) void AddExperience(int64 Amount);
    bool CanAddExperience(int64 Amount) const;
    void GrantRunLevels(int32 Count);
    UFUNCTION(BlueprintCallable) void EndRun(bool bVictory);
    int64 CalculateRunCharacterExperience(bool bVictory) const;
    UFUNCTION(BlueprintCallable) void InteractSanctuary();
    UFUNCTION(BlueprintCallable) void OpenSanctuaryMenu(int32 Tab);
    UFUNCTION(BlueprintCallable) void CloseSanctuaryMenu();
    UFUNCTION(BlueprintPure) FString GetSanctuaryPrompt() const;
    void RefreshInteractionFocus();
    bool GetFocusedInteraction(FRogueInteractionPrompt& Out) const;
    static constexpr float SanctuaryInteractionRadius=190.f;
    // Pool-named helpers remain internal compatibility for the established
    // destination/fade transaction. The rebuilt lobby activates its keystone
    // only through deliberate interaction; overlap never opens a menu.
    bool IsInsideDescentPool() const;
    bool IsDescentPoolEntryArmed() const { return DescentPoolEntry.IsArmed(); }
    bool IsPoolDestinationSession() const { return bPoolDestinationSession; }
    bool BeginDescentFromPool();
    bool IsDescentPoolDeparturePending() const { return DescentDepartureElapsed>=0.f; }
    float GetDescentPoolDepartureProgress() const;
    float GetDescentPoolFadeOpacity() const;

    ARogueEnemy* SpawnEnemy(int32 Kind, const FVector* Location = nullptr);
    ARogueEnemy* SpawnDivineSparkGuard(int32 Kind,const FVector& Location);
    FVector GetEnemySeparation(const ARogueEnemy* Enemy,FVector Position);
    void NotifyEnemySeparationMoved(ARogueEnemy* Enemy) { EnemySeparation.Moved(Enemy); }
    void InvalidateEnemySeparation() { EnemySeparation.Invalidate();InvalidateFormationBlockers(); }
    void InvalidateFormationBlockers() { bFormationBlockersDirty=true; }
    const TArray<TWeakObjectPtr<ARogueEnemy>>& GetIntactFormationBlockers();
    void BeginEnemySeparationProfile(bool bFullScan);
    FRogueEnemySeparationProfile GetEnemySeparationProfile() const { return EnemySeparation.GetProfile(); }
    int32 SpawnEncounterFormation(ERogueEncounterFormation Formation,int32 PowerEncounterIndex=INDEX_NONE,int32 ShieldRingOpportunityId=INDEX_NONE);
    int32 GetNextPowerEncounterIndex() const;
    float GetPowerEncounterDueTime(int32 Index) const;
    ARogueEnemy* GetPowerEncounterEnemy(int32 Index) const;
    bool HasCompletedPowerEncounters() const;
    FVector AdvanceFormationCenter(int32 GroupId,FVector SpawnAnchor,float DeltaSeconds,float FollowSpeed=18.f);
    ARogueEnemy* FindNearestEnemy(const FVector& From, float Range, const TArray<ARogueEnemy*>& Excluded = {}) const;
    void EnemyDefeated(ARogueEnemy* Enemy);
    int32 InvokeOdynLightning();
    void SpawnExperience(const FVector& Location, int32 Amount);
    int64 SpawnObols(const FVector& Location, int32 Amount);
    ARoguePickup* SpawnEquipmentPickup(const FVector& Location, const FRogueItem& Item);
    FString GetRunInteractionPrompt() const;
    FString GetRunInteractionTitle() const;
    TArray<FRogueWorldChoice> GetRunInteractionChoices() const;
    bool HasRunInteractionChoice() const;
    void InteractWorld();
    void ChooseWorldInteraction(int32 ChoiceId);
    void CancelWorldInteraction();
    void ApplyWorldBonuses(FRogueStats& Stats) const;
    FString GetWorldBlessingText() const;
    FString GetWorldObjectiveText() const;
    float GetWorldObjectiveProgress() const;
    void CollectItem(const FRogueItem& Item);
    void Announce(const FString& Message, float Duration = 4.f);
    FString GetEncounterChapterName() const;
    FString GetEncounterBeatText() const;
    float GetWardenArrivalMinimumDistance() const;
    FRoguePursuitSnapshot GetPursuitSnapshot() const { return Pursuit.GetSnapshot(); }
    // Requests serialize large warnings and stagger small volleys; existing warnings finish normally.
    bool TryBeginEnemyAttack(ARogueEnemy* Requester, float WarningDuration, bool bMajor);
    int32 BoonRank(int32 Index) const { return BoonRanks.IsValidIndex(Index) ? BoonRanks[Index] : 0; }
    float GetRemainingTime() const { return FMath::Max(0.f, RunDuration - RunTime); }
    FRandomStream RunRandom;
    // Immutable gameplay snapshot selected before descent; purchases cannot alter a live run.
    FRogueDifficultyEffects RunDifficulty;
    int32 RunDifficultyRanks=0;
private:
    friend class FRogueFullAuditRootedPopulationTest;
    friend class FRogueCausewayScheduleTest;
    friend class FRogueCausewayPressureTest;
    friend class URogueCausewayPressureAudit;
    friend class URogueCausewayVisualAudit;
    void TickCausewayDirector(float DeltaSeconds);
    bool SpawnCausewayChampion(int32 Index);
    void TickCausewayProcessions();
    void ResetCausewaySchedule();
    bool CausewayProcessionSlots[2][46] = {};
    FVector CausewayProcessionLogicalAnchor=FVector::ZeroVector;
    bool bCausewayProcessionAnchorSet=false;
    bool CausewayCompanySlots[9][12] = {};
    bool CausewayExtraDelivered[2] = {};
    float NextCausewayProcessionAttempt=0.f,NextCausewayCompanyAttempt[9]={},NextCausewayExtraAttempt[2]={};
    friend class FRogueFormationBlockerCacheTest;
    friend class FRogueDunesLateDensityTest;
    friend class URogueDunesLateAudit;
    friend class FRogueProjectilePersistenceTest;
    friend class FRogueShieldPincerTest;
    friend class URogueShieldPincerVisualAudit;
    friend class FRogueAshenIntegrationTest;
    friend class FRogueDunesRingDeliveryTest;
    friend class FRogueEnemySeparationTest;
    FRogueEnemySeparationIndex EnemySeparation;
    TArray<TWeakObjectPtr<ARogueEnemy>> IntactFormationBlockers;
    const TObjectPtr<ARogueEnemy>* FormationBlockersRegistry=nullptr;
    int32 FormationBlockersRegistryCount=0;
    uint64 FormationBlockersFrame=MAX_uint64,FormationBlockersBuilds=0;
    bool bFormationBlockersDirty=true;
    friend class URogueSiegeAudit;
    friend class FRogueFinalSurgeTest;
    friend class FRogueShieldRingScheduleTest;
    friend class URogueUndertowRingVisualAudit;
    friend class FRogueHostDensityTest;
    friend class FRogueWardenArrivalTest;
    friend class FRoguePursuitTest;
    friend class FRogueVictoryCollectionTest;
    friend class FRogueOdynLightningTest;
    friend class FRogueMinibossTest;
    friend class FRoguePowerEncounterScheduleTest;
    void ClearRunActors();
    void OfferNextLevel();
    bool CalculateExperienceCredit(int64 Amount,int64& Whole,double& Fraction) const;
    float SpawnCountdown = 1.f;
    float NextEliteTime = 90.f;
    // Each authored event owns its due time and retry state, independently of
    // every other event's arrival, survival, defeat or reward collection.
    bool ShieldRingDelivered[2]={false,false};
    float NextShieldRingAttempt[2]={0.f,0.f};
    void TickShieldPincerSchedule();
    bool ShieldPincerDelivered[2]={false,false},ShieldPincerExpired[2]={false,false};
    float NextShieldPincerAttempt[2]={0.f,0.f},PincerSpawnTime[2]={-1.f,-1.f};
    int32 PincerAttempts[2]={0,0};
    FName PincerLastReason[2]={NAME_None,NAME_None};
    TSet<TWeakObjectPtr<ARogueEnemy>> PincerActors;
    int32 ShieldPincerSpawnPopulationLimit=0;
    // Only scoped event transactions can use their reserved actor budgets.
    int32 ShieldRingSpawnPopulationLimit=0;
    int32 ScheduledSpawnAllocation=0; // 1: champion/boss, 2: timed formation, 3: finite Spark defender
    TSet<TWeakObjectPtr<ARogueEnemy>> MajorEncounterActors;
    TSet<TWeakObjectPtr<ARogueEnemy>> TimedFormationActors;
    struct FTimedFormationRequest
    {
        ERogueEncounterFormation Formation;
        float Due=0.f,NextAttempt=0.f;
    };
    TArray<FTimedFormationRequest> PendingTimedFormations;
    struct FTimedFormationBudget
    {
        int32 Seed=0,Count=0;
        float Duration=-1.f,Frequency=-1.f;
    };
    mutable FTimedFormationBudget CachedTimedFormationBudget;
    FRandomStream EncounterRandom;
    FRandomStream DunesLateRandom;
    // Captured at ambient spawn, so delayed kills or boss arrival cannot change
    // the scarcity normalization. Scheduled rewards never enter this ledger.
    TMap<TWeakObjectPtr<ARogueEnemy>,float> DunesLateRewardFactors;
    float GetDunesLateRewardFactor(const ARogueEnemy* Enemy) const;
    float GetDunesLateSpawnRewardFactor() const;
    int32 NextFormationId=0;
    struct FRingCenterState { FVector Center=FVector::ZeroVector;float LastTime=-1.f; };
    TMap<int32,FRingCenterState> RingCenters;
    FGuid RingCentersRunId;
    FRandomStream ExperienceRandom;
    double FinalSurgeExperienceFraction = 0.0;
    FRandomStream RarePickupRandom;
    bool bOdynLightningDropped=false;
    bool bResolvingOdynLightning=false;
    TArray<int64> DeferredVictoryExperienceIds;
    TArray<int64> VictoryExtraExperienceIds;
    FRoguePursuit Pursuit;
    int32 LastEncounterChapter = INDEX_NONE;
    float EncounterGraceUntil = 0.f;
    float NextMajorAttackTime = 0.f;
    float NextMinorAttackTime = 0.f;
    struct FPendingMajorAttack
    {
        TWeakObjectPtr<ARogueEnemy> Requester;
        float LastRequested=0.f;
    };
    TArray<FPendingMajorAttack> PendingMajorAttacks;
    bool bPreviousSharedAttackWasMajor=false;
    float NextWardenArrivalAttempt = 0.f;
    float NextMinibossArrivalAttempt = 0.f;
    bool bMinibossEncounterStarted=false;
    bool bPowerEncounterScheduleActive=false;
    TArray<TWeakObjectPtr<ARogueEnemy>> PowerEncounterEnemies;
    bool PowerEncounterCommitted[4]={false,false,false,false};
    float NextPowerEncounterAttempt[4]={0.f,0.f,0.f,0.f};
    void TickPowerEncounterSchedule();
    bool bTrialWasActive = false;
    void TickEncounterDirector(float DeltaSeconds);
    void SpawnEncounterFormation();
    void BeginWardenEncounter();
    bool FindWardenArrivalLocation(FVector& OutLocation) const;
    bool FindMajorArrivalLocation(int32 Kind,FVector& OutLocation) const;
    bool BeginMinibossEncounter(int32 PowerEncounterIndex=INDEX_NONE);
    bool bBossSpawned = false;
    float VictoryCollectionRemaining = 0.f;
    int64 VictoryExperienceId = 0;
    void BeginVictoryCollection(int64 ExperienceId);
    ERoguePhase OverviewReturnPhase = ERoguePhase::Playing;
    double ExperienceFraction = 0.0;
    int32 PendingGrantedLevels=0;
    float CleanupCountdown = 0.f;
    int32 TimeObolsDropped = 0;
    void UpdateSanctuaryFocus();
    void UpdateDescentPool();
    FRogueDescentPoolEntry DescentPoolEntry;
    bool bPoolDestinationSession=false;
    FName SelectedMapBeforePool=NAME_None;
    float DescentDepartureElapsed=-1.f,DescentRevealRemaining=0.f;
    bool bPoolConfirmationArmed=false;
    void CullDistantActors();
};
