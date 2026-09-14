#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RogueTypes.h"
#include "RogueEnemy.h"
#include "RogueWorldInteraction.h"
#include "RoguePursuit.h"
#include "RogueSanctuaryUpgrades.h"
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
    UPROPERTY(BlueprintReadOnly) bool bRunOverviewOpen = false;
    bool bArtPreview = false;
    UPROPERTY(BlueprintReadOnly) float RunTime = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") float RunDuration = 900.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") int32 MaximumEnemies = 180;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") int32 MaximumExperiencePickups = 256;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") int32 MaximumObolPickups = 96;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Run") float EnemyHealthMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float LootChance = 0.0125f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float EliteLootChance = 0.45f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float ChestGearChance = 0.18f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float HeartDropChance = 0.0015f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float MagnetDropChance = 0.0012f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float HeartHealingFraction = 0.15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drops") float OdynLightningDropChance = 0.0001f;
    // Indices 0..12 retain the existing roster; 13 is Shield Skeleton and 14 is Whirl Bat.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemies") TArray<FRogueEnemySpec> EnemyArchetypes;
    UPROPERTY(BlueprintReadOnly) int32 Level = 1;
    UPROPERTY(BlueprintReadOnly) int32 Experience = 0;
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
    UFUNCTION(BlueprintCallable) void AddExperience(int32 Amount);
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

    ARogueEnemy* SpawnEnemy(int32 Kind, const FVector* Location = nullptr);
    int32 SpawnEncounterFormation(ERogueEncounterFormation Formation);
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
private:
    friend class FRogueWardenArrivalTest;
    friend class FRoguePursuitTest;
    friend class FRogueVictoryCollectionTest;
    friend class FRogueOdynLightningTest;
    friend class FRogueMinibossTest;
    void ClearRunActors();
    void OfferNextLevel();
    float SpawnCountdown = 1.f;
    float NextEliteTime = 90.f;
    FRandomStream EncounterRandom;
    int32 NextFormationId=0;
    struct FRingCenterState { FVector Center=FVector::ZeroVector;float LastTime=-1.f; };
    TMap<int32,FRingCenterState> RingCenters;
    FGuid RingCentersRunId;
    FRandomStream ExperienceRandom;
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
    float NextWardenArrivalAttempt = 0.f;
    float NextMinibossArrivalAttempt = 0.f;
    bool bMinibossWaveReserved=false;
    bool bMinibossEncounterStarted=false;
    bool bTrialWasActive = false;
    void TickEncounterDirector(float DeltaSeconds);
    void SpawnEncounterFormation();
    void BeginWardenEncounter();
    bool FindWardenArrivalLocation(FVector& OutLocation) const;
    bool FindMajorArrivalLocation(int32 Kind,FVector& OutLocation) const;
    bool BeginMinibossEncounter();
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
    void CullDistantActors();
};
