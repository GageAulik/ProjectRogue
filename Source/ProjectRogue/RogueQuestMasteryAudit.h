#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueQuestMasteryAudit.generated.h"

class ARogueGameMode;
class ARogueHUD;
class URogueSettings;

/** Explicit unattended render audit. Every seeded achievement belongs to a transient profile. */
UCLASS()
class PROJECTROGUE_API URogueQuestMasteryAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueQuestMasteryAudit,STATGROUP_Tickables); }
private:
    bool bPrepared=false,bShot=false,bFinished=false;
    int32 Pass=0,Scene=0,Failures=0;
    double Started=0,PreparedAt=0,ShotAt=0;
    uint64 PreparedFrame=0;
    uint64 HoverFrame=0;
    uint64 HoverSwitchFrame=0;
    FName ExpectedHover;
    FString Folder,CurrentShot;
    TArray<FString> Checks,Shots,ProtectedRoots;
    TArray<FIntPoint> RequestedSizes,ViewportSizes;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Description);
    void ProtectPlayerFiles();
    void Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings);
    void PrepareBuildScene(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings,int32 Kind);
    void Capture(ARogueGameMode* Game,ARogueHUD* HUD);
    bool Click(ARogueHUD* HUD,FName Name,FVector2D Logical);
    void Finish();
};
