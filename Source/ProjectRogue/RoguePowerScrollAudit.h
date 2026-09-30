#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RoguePowerScrollAudit.generated.h"

class ARogueGameMode;
class ARogueArena;

/** Opt-in rendered verification with an isolated transient profile. */
UCLASS()
class PROJECTROGUE_API URoguePowerScrollAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override { return Type==EWorldType::Game; }
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RoguePowerScrollAudit,STATGROUP_Tickables); }
private:
    int32 Scene=0,Failures=0,Width=1920,Height=1080;
    double Started=0,PreparedAt=0,ShotAt=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    FString Folder,Shot;
    TArray<FString> Checks,Shots;
    TWeakObjectPtr<ARogueArena> Arena;
    void Check(bool Passed,const FString& Text);
    void Prepare(ARogueGameMode* Game);
    void GoTo(ARogueGameMode* Game,const FVector& Position);
    bool Collect(ARogueGameMode* Game,int64 Id);
    bool DefeatScheduled(ARogueGameMode* Game,int32 Index);
    void Freeze();
    void Finish();
};
