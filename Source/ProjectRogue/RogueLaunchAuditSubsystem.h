#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueLaunchAuditSubsystem.generated.h"

class ARogueHUD;
class ARogueGameMode;
class APlayerController;
class URogueLaunchSubsystem;

/** Dedicated, isolated review of the real opening screens and existing lobby entry. */
UCLASS()
class PROJECTROGUE_API URogueLaunchAuditSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueLaunchAuditSubsystem,STATGROUP_Tickables); }

private:
    int32 Stage=0,Failures=0,MovieFrame=0,SegmentFrame=0,Width=0,Height=0;
    double Started=0.,ShotAt=0.;
    bool bInitialized=false,bFinished=false,bMotion=false,bShotPending=false,bConsentRequired=false;
    float ReadingScale=1.f,SoundEffectsBefore=1.f,MasterVolumeBefore=1.f,CameraWidthBefore=1030.f;
    FString Folder,PendingShot,DefaultTitle;
    FVector LobbyHeroOrigin=FVector::ZeroVector;
    FVector2D LeftParallax=FVector2D::ZeroVector;
    FName Character;
    int32 Obols=0;
    int64 Experience=0;
    TArray<FGuid> Inventory,Equipment;
    TArray<int32> Talents;
    TArray<FString> Checks,Shots,Frames;

    void Check(bool bPassed,const FString& Description);
    bool Shot(ARogueHUD* HUD,const FString& Name,bool bMovie=false);
    bool MovieSegment(ARogueHUD* HUD,URogueLaunchSubsystem* Launch,int32 FrameCount);
    bool Click(ARogueHUD* HUD,FName Id);
    bool Key(ARogueHUD* HUD,APlayerController* PC,const FKey& Input);
    void NextStage();
    void Finish(ARogueHUD* HUD,ARogueGameMode* Game);
};
