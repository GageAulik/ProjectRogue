#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueSettingsMenuAudit.generated.h"

class ARogueHUD;
class ARogueGameMode;
class APlayerController;

/** Opt-in production settings review, always on an isolated transient profile. */
UCLASS()
class PROJECTROGUE_API URogueSettingsMenuAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueSettingsMenuAudit,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0,Width=0,Height=0,Obols=0;
    int64 Experience=0;
    double Started=0.,ReadyAt=0.,ShotAt=0.;
    bool bInitialized=false,bFinished=false,bShotPending=false,bSharingBefore=false,bSharingDecisionBefore=false;
    float ReadingScale=1.f,CameraBefore=1030.f,EffectsBefore=1.f,MasterBefore=1.f,PausedRunTime=0.f;
    FString Folder,PendingShot;
    FName Character;
    TArray<FGuid> Inventory,Equipment;
    TArray<int32> Talents;
    TArray<FString> Checks,Shots;

    void Check(bool bPassed,const FString& Description);
    void MoveTo(int32 Next);
    bool Shot(ARogueHUD* HUD,const FString& Name);
    bool Click(ARogueHUD* HUD,FName Id,float HorizontalFraction=.5f);
    bool Key(ARogueHUD* HUD,APlayerController* PC,const FKey& Input);
    void CheckPanel(ARogueHUD* HUD,int32 Page);
    void Finish(ARogueHUD* HUD,ARogueGameMode* Game);
};
