#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "InputCoreTypes.h"
#include "RogueRunUpgradeAudit.generated.h"
class ARogueHUD;
class ARogueProjectile;
UCLASS()
class PROJECTROGUE_API URogueRunUpgradeAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override { return Type==EWorldType::Game; }
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueRunUpgradeAudit,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0;
    double Started=0,StageStarted=0;
    float ReadingScale=1.f;
    bool bFinished=false,bPrepared=false,bShot=false;
    FString Folder;
    TArray<FString> Checks,Shots;
    TArray<TWeakObjectPtr<ARogueProjectile>> MobilityBlades;
    FVector MobilityOrigin=FVector::ZeroVector;
    void Check(bool Passed,const FString& Text);
    bool Click(ARogueHUD* HUD,FName Id);
    bool Press(FKey Key);
    void PointAt(ARogueHUD* HUD,FVector2D Position);
    bool Capture(ARogueHUD* HUD,const FString& Name);
    void Advance();
    void Finish();
};
