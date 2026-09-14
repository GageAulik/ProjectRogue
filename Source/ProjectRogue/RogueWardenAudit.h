#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueWardenAudit.generated.h"
class ARogueGameMode;
class ARogueEnemy;

/** Opt-in rendered check: real Warden casts, warnings, projectiles and ground. */
UCLASS()
class PROJECTROGUE_API URogueWardenAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueWardenAudit,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0;
    double Started=0,StageStarted=0;
    bool bFinished=false,bShotPending=false,bPrepared=false;
    FString Folder;
    TArray<FString> Checks,Shots;
    TWeakObjectPtr<ARogueEnemy> Boss;
    FVector HeroPosition=FVector::ZeroVector,BossPosition=FVector::ZeroVector;
    void Check(bool bPassed,const FString& Name);
    void Advance();
    bool Shot(const FString& Name);
    void BeginPattern(ARogueGameMode* Game,int32 Phase,int32 Attack);
    void Simulate(ARogueGameMode* Game,float Seconds);
    void Finish();
};
