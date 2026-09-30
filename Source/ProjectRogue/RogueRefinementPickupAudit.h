#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueRefinementPickupAudit.generated.h"
class ARoguePickup;
class ARogueArena;
class ARogueGameMode;
class ARogueHUD;

/** Small protected game-rendered review of pickup presentation at gameplay zoom. */
UCLASS()
class PROJECTROGUE_API URogueRefinementPickupAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override{return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override{RETURN_QUICK_DECLARE_CYCLE_STAT(RogueRefinementPickupAudit,STATGROUP_Tickables);}
private:
    double Started=0,PreparedAt=0;
    int32 Scene=0,Failures=0,Width=0,Height=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    FString Folder;
    TWeakObjectPtr<ARogueArena> Arena;
    TArray<TWeakObjectPtr<ARoguePickup>> Gear,Controls;
    TArray<FVector> BeamOffsets;
    TArray<FString> Checks,Shots;
    void Check(bool Passed,const FString& Text);
    void Prepare(ARogueGameMode* Game,ARogueHUD* HUD);
    void Finish();
};
