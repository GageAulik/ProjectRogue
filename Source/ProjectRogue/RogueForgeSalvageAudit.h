#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "InputCoreTypes.h"
#include "RogueProgression.h"
#include "RogueForgeSalvageAudit.generated.h"

class ARogueGameMode;
class ARogueHUD;

/** Explicitly opted-in rendered audit using a disposable profile. */
UCLASS()
class PROJECTROGUE_API URogueForgeSalvageAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override { return Type==EWorldType::Game; }
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueForgeSalvageAudit,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    int32 Stage=0,Failures=0,Width=0,Height=0,BeforeObols=0,BeforeCount=0,ExpectedValue=0,HeldCount=0,HeldObols=0;
    double Started=0,PreparedAt=0,ShotAt=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    FString Folder,Shot;
    TArray<FString> Checks,Shots;
    FGuid Common,Magic,Rare,Unique,Legendary,Locked,Favorite,OtherEquipped,Pending,Spare;
    FRogueSalvageQuote BulkQuote;
    void Check(bool Passed,const FString& Text);
    bool PointAt(ARogueHUD* HUD,FVector2D Position);
    bool Click(ARogueHUD* HUD,FName Id,bool bHold=false);
    bool ClickItem(ARogueHUD* HUD,const FGuid& Id,bool bHold=false);
    void ReleasePointer(ARogueHUD* HUD);
    bool Press(ARogueHUD* HUD,FKey Key);
    void Focus(ARogueHUD* HUD,const FGuid& Id);
    void Prepare(ARogueGameMode* Game,ARogueHUD* HUD);
    void Seed(ARogueGameMode* Game,ARogueHUD* HUD);
    void Finish();
};
