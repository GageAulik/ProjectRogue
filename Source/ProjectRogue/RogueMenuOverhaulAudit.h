#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueMenuOverhaulAudit.generated.h"
class ARogueHUD;
UCLASS()
class PROJECTROGUE_API URogueMenuOverhaulAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueMenuOverhaulAudit,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0,SliderStep=0,KeywordStep=0;
    double Started=0,StageStarted=0;
    bool Finished=false,ShotPending=false;
    FString Folder;
    TArray<FString> Checks,Shots;
    float ReadingScale=1;
    void Check(bool Passed,const FString& Description);
    void Advance();
    bool Shot(ARogueHUD* HUD,const FString& Name);
    bool Click(ARogueHUD* HUD,FName Name,FVector2D Logical);
    FVector2D Pixel(FVector2D Logical) const;
    void Finish();
};
