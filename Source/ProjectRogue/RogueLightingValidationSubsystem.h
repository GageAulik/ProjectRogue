#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueLightingValidationSubsystem.generated.h"

class ARogueGameMode;
class ARogueEnemy;
class USceneComponent;
class AActor;

/** Explicitly opted-in, transient-profile paired presentation/performance review. */
UCLASS()
class PROJECTROGUE_API URogueLightingValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueLightingValidation,STATGROUP_Tickables); }
private:
    struct FTiming
    {
        FString Scene;
        int32 Round=0,Enabled=0,Enemies=0,Projectiles=0;
        TArray<double> Milliseconds;
    };
    int32 Scene=0,Round=0,Mode=0,Frames=0,Failures=0,SampleFrames=240;
    double Started=0,LastFrame=0,PhaseStarted=0;
    bool bPrepared=false,bFinished=false;
    bool bViewportAudit=false;
    TArray<TWeakObjectPtr<AActor>> ViewportFixtures;
    TArray<TWeakObjectPtr<USceneComponent>> ViewportEmitters;
    FString Folder,Fingerprint,SceneName;
    FVector ArenaCenter=FVector::ZeroVector;
    TArray<FString> Checks,Shots,SceneRecords,MaterialRecords;
    TArray<FTiming> Timings;
    FTiming CurrentTiming;
    void Check(bool Passed,const FString& Description);
    void PrepareScene(ARogueGameMode* Game);
    void PrepareViewportScene(ARogueGameMode* Game);
    void FreezePresentation();
    FString SceneFingerprint() const;
    void SetEnabled(bool Enabled);
    void BeginRound();
    void Capture(const FString& Name);
    void RecordMaterialState(const FString& Name);
    void Finish();
};
