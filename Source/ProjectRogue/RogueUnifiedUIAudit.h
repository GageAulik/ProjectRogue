#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueUnifiedUIAudit.generated.h"

class ARogueGameMode;
class ARogueHUD;
class URogueSettings;

/** Bounded, opt-in production UI captures on disposable profiles and preferences. */
UCLASS()
class PROJECTROGUE_API URogueUnifiedUIAuditSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueUnifiedUIAudit,STATGROUP_Tickables); }
private:
    int32 Scene=0,Failures=0,PreparedObols=0;
    bool bPrepared=false,bShot=false,bFinished=false,bCursorPrepared=false;
    double Started=0,PreparedAt=0,ShotAt=0;
    uint64 PreparedFrame=0;
    float OriginalCameraWidth=0.f;
    FRotator OriginalCameraRotation=FRotator::ZeroRotator;
    FVector ScenicLogicalPosition=FVector::ZeroVector;
    FString Folder,CurrentShot,PreparedQuestState;
    TArray<int32> PreparedTalentRanks;
    TArray<FGuid> PreparedEquipped;
    TArray<FString> Checks,Shots,Observations,ProtectedRoots,BeforeReferences;
    TArray<FIntPoint> ExpectedSizes;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TMap<FString,FDateTime> ProtectedTimestamps;
    TSet<FString> ExistingProtectedFiles;
    void Check(bool Passed,const FString& Description);
    void ProtectPlayerFiles();
    void FreezeActors(bool bHideCombat=false);
    void ReturnToSanctuary(ARogueGameMode* Game);
    void Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings);
    bool PreparePowerRun(ARogueGameMode* Game,bool bAcquire,bool bRequiredEvolution);
    bool FindHit(ARogueHUD* HUD,FName Name,FVector2D& Pixel) const;
    bool Click(ARogueHUD* HUD,FName Name);
    void Capture(ARogueGameMode* Game,ARogueHUD* HUD);
    void AfterCapture(ARogueGameMode* Game,ARogueHUD* HUD);
    void Finish();
};
