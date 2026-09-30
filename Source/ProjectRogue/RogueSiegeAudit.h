#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueSiegeAudit.generated.h"

/** Opt-in packaged maximum-density audit. Uses an isolated transient profile. */
UCLASS()
class PROJECTROGUE_API URogueSiegeAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override { return Type==EWorldType::Game; }
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueSiegeAudit,STATGROUP_Tickables); }
private:
    double Started=0,SceneStarted=0,LastFrame=0,LastCapture=0;
    int32 Stage=0,Failures=0,PeakEnemies=0,PeakVisible=0,PeakThreats=0,PeakLabels=0,PeakShots=0,PeakVFX=0,PeakWarnings=0;
    int32 PopulationLimit=360,HostRank=0;
    bool bFinished=false;
    FString Folder;
    TArray<double> Frames,SteadyFrames;
    double SteadyEnemyTotal=0,SteadyVisibleTotal=0,SteadyThreatTotal=0;
    int32 SteadyDensitySamples=0,SteadyDenseFrames=0,SeededEnemies=0;
    int32 CrowdedTextSamples=0,PeakCrowdedLabels=0,PeakCrowdedNormalLabels=0;
    TArray<FString> Checks,Shots;
    void Check(bool Passed,const FString& Text);
    void Finish();
};
