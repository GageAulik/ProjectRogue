#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueTypes.h"
#include "RogueAscensionValidationSubsystem.generated.h"

class ARogueGameMode;
class URogueProgression;
class ARogueEnemy;
class ARogueSummon;

/** Opt-in rendered feature validation. Requires both RogueAscension and unattended. */
UCLASS()
class PROJECTROGUE_API URogueAscensionValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueAscensionValidation,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> TransientProfile;
    int32 Stage=0, Failures=0, MaximumEnemies=0, MinimumEnemies=MAX_int32, MaximumSummons=0, MaximumProjectiles=0, MaximumChains=0;
    float Elapsed=0, LastFill=0, LastChoice=0, LastDodge=0, SavedRunTime=0, InterfaceScale=1, ShotHoldUntil=0;
    double LastFrame=0;
    bool bHoldChoice=false, bStress=false, bFinished=false;
    bool bStressShotOne=false, bStressShotTwo=false, bStressShotThree=false;
    FVector SavedHeroPosition=FVector::ZeroVector;
    TArray<float> FrameTimes;
    TArray<FString> Checks, Shots;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    TArray<TWeakObjectPtr<ARogueEnemy>> ChainTargets;
    TMap<TWeakObjectPtr<ARogueSummon>,FVector> FrozenAllies;
    FGuid ForgeItem, ForgeTransaction;
    int32 ForgePrice=0, ForgeBank=0, RebaseBefore=0, RewardBank=0, RewardInventory=0;
    FString InteractionTitle;
    FString OutputFolder;
    FString Folder() const;
    void Check(bool Passed,const FString& Name);
    bool Shot(const FString& Name);
    bool BuyPath(int32 Index);
    void ChooseCharacter(FName Id,FName FirstKeystone,FName SecondKeystone);
    void SetPower(FName Id,int32 Rank,ERogueRarity Quality);
    void SavePauseSnapshot();
    bool IsPauseSnapshotUnchanged() const;
    void CaptureProtectedFiles();
    void Finish();
};
