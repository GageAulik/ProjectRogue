#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueCrossroadsAudit.generated.h"

class ARogueGameMode;
class ARogueHUD;
class URogueSettings;

/** Opt-in rendered fixtures; only an unattended transient profile can run them. */
UCLASS()
class PROJECTROGUE_API URogueCrossroadsAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueCrossroadsAudit,STATGROUP_Tickables);}
private:
    struct FScene {FString Name;int32 Kind=0,Index=0;};
    TArray<FScene> Scenes;
    TArray<FString> Checks,Shots,OfferingRecords;
    FString Folder,CurrentShot;
    double Started=0,PreparedAt=0,ShotAt=0;
    uint64 PreparedFrame=0;
    int32 Pass=0,Scene=0,Failures=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    void Check(bool Passed,const FString& Description);
    void Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings);
    void Freeze();
    bool Click(ARogueHUD* HUD,FName Name,FVector2D Within=FVector2D(.5,.5));
    void Capture(ARogueGameMode* Game,ARogueHUD* HUD);
    void AfterCapture(ARogueGameMode* Game,ARogueHUD* HUD);
    void Finish();
};
