#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RoguePowerMotionAudit.generated.h"

class ARogueGameMode;
class ARogueEnemy;
class ARogueProjectile;

/** Fixed-step recordings of real power delivery, isolated from player saves and ordinary combat AI. */
UCLASS()
class PROJECTROGUE_API URoguePowerMotionAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RoguePowerMotionAudit,STATGROUP_Tickables); }
private:
    int32 Clip=0,Frame=0,Failures=0,CadenceCard=0;
    bool bPrepared=false,bShot=false,bFinished=false,bTriggered=false,bCapturingCard=false;
    bool bObservedDelivery=false,bObservedTravel=false,bObservedRelease=false,bObservedArming=false;
    bool bObservedBloomGrowth=false,bObservedBloomWither=false,bObservedHeat=false;
    int32 MaximumProjectiles=0,MaximumClusters=0,VisualFrames=0;
    double Started=0,PreparedAt=0,ShotAt=0;
    uint64 PreparedFrame=0;
    float SimulationTime=0.f,FirstDamageAt=-1.f,MaximumTravel=0.f,MaximumBloomRadius=0.f,CameraWidth=0.f;
    FVector Origin=FVector::ZeroVector,Aim=FVector::ForwardVector,Side=FVector::RightVector;
    FRotator CameraRotation=FRotator::ZeroRotator;
    FString Folder,CurrentShot,PendingCardShot;
    TArray<FString> Checks,Shots,CardShots,CardReports,ClipReports,FrameReports,ProtectedRoots;
    TArray<TWeakObjectPtr<ARogueEnemy>> Targets;
    TMap<TWeakObjectPtr<ARogueProjectile>,FVector> ProjectileOrigins;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Description);
    void ProtectPlayerFiles();
    void FreezeActors();
    bool FindFixtureGround(ARogueGameMode* Game);
    void Prepare(ARogueGameMode* Game);
    void Advance(ARogueGameMode* Game);
    void Sample(ARogueGameMode* Game,bool bRecordFrame);
    void FinishClip(ARogueGameMode* Game);
    void PrepareCadenceCard(ARogueGameMode* Game);
    void Finish();
};
