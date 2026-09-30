#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueQuestBoardAudit.generated.h"

class ARogueGameMode;
class ARogueHUD;
class URogueSettings;

/** Opt-in screenshots of production UI, using only isolated progression fixtures. */
UCLASS()
class PROJECTROGUE_API URogueQuestBoardAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueQuestBoardAudit,STATGROUP_Tickables); }
private:
    int32 Scene=0,Pass=0,Failures=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    double Started=0,PreparedAt=0,ShotAt=0;
    uint64 PreparedFrame=0;
    FString Folder,CurrentShot,PreparedQuestState;
    TArray<FString> Checks,Shots,ProtectedRoots;
    TArray<FIntPoint> ExpectedSizes;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Description);
    void ProtectPlayerFiles();
    void Prepare(ARogueGameMode* Game,ARogueHUD* HUD,URogueSettings* Settings);
    void Capture(ARogueGameMode* Game,ARogueHUD* HUD);
    void Finish();
};
