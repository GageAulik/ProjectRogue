#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueUnboundValidationSubsystem.generated.h"

class ARogueGameMode;
class ARogueEnemy;
class URogueProgression;

/** Explicit unattended, nonpersistent presentation fixtures; never a balance playthrough. */
UCLASS()
class PROJECTROGUE_API URogueUnboundValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueUnboundValidation,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    UPROPERTY() TArray<TObjectPtr<ARogueEnemy>> Crowd;
    UPROPERTY() TObjectPtr<ARogueEnemy> Elite;
    int32 Stage=0,Failures=0;
    uint64 PreparedFrame=0;
    float Elapsed=0.f,StageStarted=0.f,ShotHoldUntil=0.f,InterfaceScale=1.f;
    double WallStarted=0.;
    bool bPrepared=false,bObserved=false,bFinished=false;
    FString OutputFolder;
    TArray<FString> Checks,Shots,ProtectedRoots;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool bPassed,const FString& Name);
    void Advance();
    bool Shot(const FString& Name);
    void StartFixture(ARogueGameMode* Game,FName Character,FName NamedWeapon=NAME_None);
    ARogueEnemy* Enemy(ARogueGameMode* Game,int32 Kind,const FVector& Position);
    bool Grant(ARogueGameMode* Game,FName Power);
    void AdvanceEffects(float Seconds);
    void AdvanceArmies(ARogueGameMode* Game,float Seconds);
    void CheckArmies(ARogueGameMode* Game,bool bNecklace);
    void ProtectPlayerFiles();
    void Finish();
    void TickMiniboss(float DeltaSeconds);
    void TickFissure(float DeltaSeconds);
};
