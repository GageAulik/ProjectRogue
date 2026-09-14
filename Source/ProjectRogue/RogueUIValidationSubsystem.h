#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueUIValidationSubsystem.generated.h"

class ARogueGameMode;
class ARogueHUD;
class URogueProgression;

/** Short, opt-in rendered UI checks. Never selects a persistent player profile. */
UCLASS()
class PROJECTROGUE_API URogueUIValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueUIValidation,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    int32 Stage=0, Failures=0;
    float Elapsed=0, InterfaceScale=1, ShotHoldUntil=0, FrozenRunTime=0;
    bool bFinished=false;
    FDateTime StartedUtc;
    FString OutputFolder;
    TArray<FString> Checks, Shots;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Name);
    bool Shot(const FString& Name);
    void ProtectPlayerFiles();
    FString InventoryFingerprint() const;
    void CheckFilters(ARogueHUD* HUD);
    bool BuyPath(int32 Index);
    void SelectCharacterTree(ARogueGameMode* Game,ARogueHUD* HUD,FName CharacterId,FName KeystoneId);
    void FocusTalent(ARogueHUD* HUD,FName TalentId);
    void CheckFullTree(ARogueHUD* HUD);
    void CheckLockedTalent(ARogueHUD* HUD,FName TalentId);
    void CheckIconMappings(ARogueHUD* HUD);
    void Finish();
};
