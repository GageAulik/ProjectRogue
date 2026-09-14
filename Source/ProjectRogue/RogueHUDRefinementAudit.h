#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueHUDRefinementAudit.generated.h"
class ARogueHUD;
class ARogueGameMode;
enum class ERogueWorldSite : uint8;

UCLASS()
class PROJECTROGUE_API URogueHUDRefinementAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueHUDRefinementAudit,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0,ShrineUsed=0;
    double Started=0,StageStarted=0;
    float ReadingScale=1;
    bool bFinished=false,bShotPending=false;
    FString Folder;
    TArray<FString> Checks,Shots;
    void Check(bool bPassed,const FString& Description);
    void Advance();
    bool Shot(ARogueHUD* HUD,const FString& Name);
    bool Click(ARogueHUD* HUD,FName Name,FVector2D Logical);
    FVector2D Pixel(FVector2D Logical) const;
    bool OpenSite(ARogueGameMode* Game,ERogueWorldSite Kind);
    void Finish();
};
