#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueApprovedCharacterAudit.generated.h"

class ARogueGameMode;
class ARogueHero;

/** Opt-in, transient renderer check of the approved cast in production presentation. */
UCLASS()
class PROJECTROGUE_API URogueApprovedCharacterAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueApprovedCharacterAudit,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0;
    bool bPrepared=false,bShot=false,bFinished=false;
    double Started=0,PreparedAt=0,ShotAt=0;
    uint64 PreparedFrame=0;
    FString Folder,CurrentShot;
    TArray<FString> Checks,Shots;
    UPROPERTY() TArray<TObjectPtr<ARogueHero>> Cast;
    TArray<FVector> GroundPositions;
    void Check(bool Passed,const FString& Description);
    void FreezeActors();
    void Prepare(ARogueGameMode* Game);
    void Finish();
};
