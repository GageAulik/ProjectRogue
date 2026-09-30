#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueTypes.h"
#include "RogueBalanceSubsystem.generated.h"

class ARogueGameMode;
class ARogueHero;
class URogueProgression;

/** Opt-in normal-rule bot. -RogueBalance -unattended -benchmark -fps=60 -nullrhi */
UCLASS()
class PROJECTROGUE_API URogueBalanceSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueBalance, STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> TemporaryProfile;
    UPROPERTY() TObjectPtr<URogueProgression> EarnedProfile;
    UPROPERTY() TArray<FRogueItem> StarterInventory;
    TArray<FString> Reports;
    int32 Attempt = 0;
    int32 BaselineAttempts = 1;
    FString ActiveBuild;
    FString OutputFolder;
    // Opt-in paired fixtures. These never affect the ordinary balance driver.
    FString Comparison;
    FName ComparisonSignatureId;
    FString StartingSnapshot;
    TArray<FString> ComparisonSnapshots;
    TArray<FString> ScrollAcquisitions;
    int32 NextComparisonCheckpoint = 0;
    bool bComparisonBossSnapshot = false;
    float FoundationTime = -1.f;
    float LegendaryTime = -1.f;
    int32 MaximumAllies = 0;
    int32 MaximumGhosts = 0;
    int32 MaximumSkeletons = 0;
    int32 MaximumWardenPhase = 0;
    int32 WardenAttackMask = 0;
    int32 MaximumTalosPhase = 0,TalosAttackMask = 0;
    int32 StartingObols = 0;
    int32 StartingCharacterLevel = 1;
    int32 ConfiguredCharacterLevel = 25;
    int32 ConfiguredGearLevel = 15;
    int32 ConfiguredDifficultyRanks = 10;
    int32 ConfiguredQuestCount = 100;
    bool bConfiguredVeteran = false;
    bool bFullFlow = false;
    int32 ConfiguredRestlessHostRank = 0;
    float DiagnosticLife = 0.f;
    int32 AcquisitionChoices = 0;
    int32 InvalidChoiceOffers = 0;
    int32 InvalidAcquisitionChanges = 0;
    int32 MaximumCollectedScrolls = 0;
    int32 MaximumDefeatedChampions = 0;
    int32 SuccessfulDeadlineAttempts = 0;
    int32 Dodges = 0;
    int32 MaximumEnemies = 0;
    int32 ChoiceCount = 0;
    int32 MaximumPowers = 0;
    int32 StartingQuestCount = 0;
    int32 WeaponUpgradeChoices = 0;
    float DecisionCountdown = 0.f;
    float LastHealth = 100.f;
    float MinimumHealth = 100.f;
    float ObservedHealthLoss = 0.f;
    float AttemptElapsed = 0.f;
    float NextProgressLog = 60.f;
    float BossFirstSeen = -1.f;
    float MinimumBossHealth = 0.f;
    double StartedWallTime = 0.0;
    float MaximumDelta = 0.f;
    bool bInitialized = false;
    bool bAttemptActive = false;
    bool bFinished = false;
    FName BalanceCharacterId = TEXT("FallenHoplite");
    FName BalanceMapId = TEXT("ShoresOfStyx");
    ERogueWeapon ActiveWeapon = ERogueWeapon::Spear;
    FVector2D PreviousInput = FVector2D::ZeroVector;
    FVector RoamAnchor = FVector::ZeroVector;
    FVector LastDecisionPosition = FVector::ZeroVector;
    void StartAttempt(ARogueGameMode* Mode);
    void ConfigureVeteran();
    void ConfigureComparison();
    FString CaptureComparisonSnapshot(ARogueGameMode* Mode, const FString& Label) const;
    FString CaptureComparisonDamage(ARogueGameMode* Mode) const;
    FString ScenarioName() const;
    void FinishAttempt(ARogueGameMode* Mode, const FString& Outcome);
    void Finish();
    void DecideMovement(ARogueGameMode* Mode, ARogueHero* Hero);
    void ChooseBoon(ARogueGameMode* Mode);
};
