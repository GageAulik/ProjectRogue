#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueCausewayVisualAudit.generated.h"

class ARogueGameMode;
class ARogueArena;
class URogueProgression;
class FJsonObject;

/** Explicit unattended rendering fixture; never writes a player profile. */
UCLASS()
class PROJECTROGUE_API URogueCausewayVisualAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override {return Type==EWorldType::Game;}
    virtual void Tick(float DeltaSeconds) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueCausewayVisualAudit,STATGROUP_Tickables);}
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    UPROPERTY() TArray<TObjectPtr<UObject>> Assets;
    TWeakObjectPtr<ARogueArena> Arena;
    FString Folder;
    TArray<FString> Shots,Checks;
    TArray<TSharedPtr<FJsonObject>> SceneMetrics;
    TArray<double> FrameMilliseconds;
    int32 Scene=0,Failures=0,Width=0,Height=0;
    double Started=0,PreparedAt=0;
    bool bReady=false,bPrepared=false,bShot=false,bFinished=false,bRefinementOnly=false,bIdolOnly=false;
    void Check(bool Passed,const FString& Text);
    void Prepare(ARogueGameMode* Game);
    void RecordSceneMetrics(ARogueGameMode* Game,const FString& Shot);
    void Finish();
};
