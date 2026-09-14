#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueCombatWavesAuditSubsystem.generated.h"

class ARogueHUD;

/** Opt-in, unattended-only validation using real gameplay and rendered HUD input. */
UCLASS()
class PROJECTROGUE_API URogueCombatWavesAuditSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueCombatWavesAuditSubsystem,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0;
    double Started=0,StageStarted=0;
    float ReadingScale=1.f,PausedAge=0.f;
    double DenseDrawMilliseconds=0;
    int32 DenseDrawSamples=0;
    bool bFinished=false,bShotPending=false;
    FString Folder,Samples;
    TArray<FString> Checks,Shots;
    void Check(bool bPassed,const FString& Description);
    void Advance();
    FVector2D Pixel(FVector2D Logical) const;
    bool Click(ARogueHUD* HUD,FName Name,FVector2D Logical);
    bool Shot(ARogueHUD* HUD,const FString& Name);
    void Finish();
};
