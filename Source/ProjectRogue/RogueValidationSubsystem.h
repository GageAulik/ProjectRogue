#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueValidationSubsystem.generated.h"

/** Opt-in automated playthrough. Never active in a normal game or touching a normal profile. */
UCLASS()
class PROJECTROGUE_API URogueValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueValidation,STATGROUP_Tickables); }
private:
    int32 Stage=0;
    float Elapsed=0;
    float LastFill=0;
    float LastDodge=0;
    float ChoiceWait=0;
    int32 StartInventory=0;
    int32 StartObols=0;
    int32 MaximumCrowd=0;
    int32 MinimumCrowd=9999;
    FVector MovementStart=FVector::ZeroVector;
    double LastFrame=0;
    TArray<float> FrameTimes;
    TArray<FString> Checks;
    int32 Failures=0;
    int64 MagnetShardsBefore=0;
    uint64 MagnetAudioBefore=0;
    FGuid RelicSmokeItem;
    FGuid RelicSmokeTransaction;
    int32 RelicSmokeCost=0;
    int32 RelicSmokeObols=0;
    FVector RelicSmokeCenter=FVector::ZeroVector;
    void Check(bool bPassed,const FString& Name);
    void Shot(const FString& Name);
    void Finish();
    void SetupAnimationInspection(int32 WeaponIndex);
};
