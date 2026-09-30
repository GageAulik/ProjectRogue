#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RoguePowerScrollMotionAudit.generated.h"

class ARogueGameMode;
class ARogueArena;
class ARogueHUD;

/** Opt-in capture of consecutive rendered frames, with an isolated run profile. */
UCLASS()
class PROJECTROGUE_API URoguePowerScrollMotionAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override{return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override{RETURN_QUICK_DECLARE_CYCLE_STAT(RoguePowerScrollMotionAudit,STATGROUP_Tickables);}
private:
    int32 Frame=0,Failures=0,Width=1920,Height=1080;
    double Started=0,RequestedAt=0,MaxStep=0;
    bool bFinished=false,bPending=false,bHadPrevious=false,bCollected=false;
    int64 PrimaryId=0;
    FVector2D Previous=FVector2D::ZeroVector;
    FString Folder,Shot;
    TArray<FString> Checks,Frames;
    TWeakObjectPtr<ARogueArena> Arena;
    void Check(bool Passed,const FString& Text);
    void Finish();
    void PrepareFrame(ARogueGameMode* Game);
    void VerifyFrame(ARogueGameMode* Game,ARogueHUD* HUD);
};
