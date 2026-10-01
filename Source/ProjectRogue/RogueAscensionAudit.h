#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueAscensionAudit.generated.h"
class ARogueGameMode;
class ARogueEnemy;
class ARogueProjectile;
class UTexture2D;
class UMaterialInterface;
UCLASS()
class PROJECTROGUE_API URogueAscensionAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueAscensionAudit,STATGROUP_Tickables); }
private:
    UPROPERTY(Transient) TObjectPtr<UTexture2D> SparkCaptureTexture;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> SparkCaptureMaterial;
    int32 Clip=0,Frame=0,Failures=0,UIStage=0,Resolution=0,MaxSummonAttacks=0,MaxProjectiles=0,VisualFrames=0;
    bool bPrepared=false,bShot=false,bFinished=false,bUI=false,bTriggered=false,bSparkReadinessLogged=false;
    double Started=0,PreparedAt=0,ShotAt=0;
    uint64 PreparedFrame=0;
    float SimulationTime=0,Damage=0,MaxTravel=0,CameraWidth=0;
    FVector Origin=FVector::ZeroVector,Aim=FVector::ForwardVector,Side=FVector::RightVector;
    FString Folder,CurrentShot;
    TArray<FName> Selected;
    TArray<FString> Checks,Shots,UIShots,ClipReports,FrameReports,ProtectedRoots;
    TArray<TWeakObjectPtr<ARogueEnemy>> Targets;
    TArray<FVector> TargetOrigins;
    TMap<TWeakObjectPtr<ARogueProjectile>,FVector> ProjectileOrigins;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Description);
    void ProtectPlayerFiles();
    void FreezeActors();
    bool FindFixtureGround(ARogueGameMode* Game);
    void Prepare(ARogueGameMode* Game);
    void Advance(ARogueGameMode* Game);
    void Sample(ARogueGameMode* Game);
    void FinishClip(ARogueGameMode* Game);
    void PrepareUI(ARogueGameMode* Game);
    void Finish();
};
