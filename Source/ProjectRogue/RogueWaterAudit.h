#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueWaterAudit.generated.h"
class ARogueGameMode;
class ARogueArena;

/** Unattended visual review of real hero movement against streamed river geometry. */
UCLASS()
class PROJECTROGUE_API URogueWaterAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueWaterAudit,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0,MovementSamples=0,BlockedSamples=0,Seed=0;
    double Started=0,StageStarted=0;
    bool bFinished=false,bShotPending=false;
    FString Folder,Snapshots;
    TArray<FString> Checks,Shots;
    FVector RiverCenter=FVector::ZeroVector,StartPosition=FVector::ZeroVector;
    FVector BridgeCenter=FVector::ZeroVector,FarBank=FVector::ZeroVector,LogicalOffset=FVector::ZeroVector;
    void Check(bool bPassed,const FString& Description);
    void Advance();
    bool Shot(const FString& Name);
    bool FindRiver(ARogueGameMode* Game,ARogueArena* Arena);
    bool WalkTo(ARogueGameMode* Game,FVector Goal,float MaximumSeconds);
    void Sample(ARogueGameMode* Game,const FString& Name);
    void Finish();
};
