#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueMenuOverhaulAudit.generated.h"
class ARogueHUD;
class ARogueGameMode;
class APlayerController;
class URogueSettings;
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
    bool bConsentAccept=false,bConsentExpectSaved=false;
    int32 ConsentObols=0;
    int64 ConsentExperience=0;
    FName ConsentCharacter;
    TArray<FGuid> ConsentInventory,ConsentEquipped;
    TArray<int32> ConsentTalents;
    void TickStartupConsent(ARogueGameMode* Game,ARogueHUD* HUD,APlayerController* Controller,URogueSettings* Settings,double Now);
    void Check(bool Passed,const FString& Description);
    void Advance();
    bool Shot(ARogueHUD* HUD,const FString& Name);
    bool Click(ARogueHUD* HUD,FName Name,FVector2D Logical);
    FVector2D Pixel(FVector2D Logical) const;
    void Finish();
};
