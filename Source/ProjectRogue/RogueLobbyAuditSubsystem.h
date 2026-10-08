#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueLobbyPixel.h"
#include "GPUProfiler.h"
#include "RogueLobbyAuditSubsystem.generated.h"

class ARogueHUD;
class ARogueGameMode;
class ARoguePlayerController;
class URogueLobbyPixelComponent;

/** Explicit isolated integration review; normal play never creates this subsystem. */
UCLASS()
class PROJECTROGUE_API URogueLobbyAuditSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueLobbyAudit, STATGROUP_Tickables); }
private:
    bool bReady=false,bFinished=false,bPending=false,bMotion=false,bProfile=false,bHardware=false,bStepRunning=false;
    bool bOriginalFixed=false;
    int32 Stage=0,Station=1,View=0,Treatment=0,Settle=0,Frame=0,FramesPerTreatment=60,Width=0,Height=0,Failures=0;
    int32 WarmFrames=0,WarmRequiredFrames=8,WarmReturnStage=0,PreparedView=-1,PreparedStation=-1;
    bool bPoolPrepared=false,bDeparturePrepared=false;
    int32 ProfileRound=0,ProfileWarmFrames=0,ProfileFrames=0,DisjointTimings=0;
    double Started=0,ShotAt=0,OriginalFixedDelta=0;
    float ReadingScale=1.f,CameraWidth=0,ComparisonTime=0;
    FRotator CameraRotation=FRotator::ZeroRotator;
    FVector CameraPosition=FVector::ZeroVector,HeroOrigin=FVector::ZeroVector,MotionOrigin=FVector::ZeroVector;
    FName OriginalCharacter,OriginalMap;
    int64 OriginalExperience=0;
    int32 OriginalObols=0;
    TArray<FGuid> OriginalInventory,OriginalEquipment;
    TArray<int32> OriginalTalents;
    FString Folder,PendingPath;
    TArray<FString> Checks,Shots,FrameRecords;
    TArray<double> GPU[4];
    float MotionMaximumDistance[3]={0.f,0.f,0.f};
    FRHIGPUFrameTimeHistory::FState GPUHistory;
    void Check(bool bPassed,const FString& Description);
    bool Capture(ARogueHUD* HUD,const FString& Relative,bool bMovie=false);
    bool Click(ARogueHUD* HUD,FName Id);
    void SetKeys(ARoguePlayerController* Controller,int32 Direction);
    void BeginWorldWarmup(ARoguePlayerController* Controller,int32 ReturnStage,int32 RequiredFrames=5);
    void ProfileTick(ARoguePlayerController* Controller,URogueLobbyPixelComponent* Pixel);
    void Finish(ARogueGameMode* Game,ARoguePlayerController* Controller,URogueLobbyPixelComponent* Pixel);
};
