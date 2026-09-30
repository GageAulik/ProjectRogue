#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueSpellEffectsAudit.generated.h"

class ARogueGameMode;
class ARogueProjectile;

/** Explicit unattended visual review on the real game floor; never a player profile. */
UCLASS()
class PROJECTROGUE_API URogueSpellEffectsAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueSpellEffectsAudit,STATGROUP_Tickables); }
private:
    int32 Scene=0,Failures=0;
    bool bPrepared=false,bShot=false,bFinished=false,bArtWarmed=false,bEmberAnimation=false,bMoonAnimation=false,bGroundAnimation=false;
    double Started=0,PreparedAt=0,ShotAt=0,WarmupAt=0;
    uint64 PreparedFrame=0;
    FVector Origin=FVector::ZeroVector;
    FVector MoonOrigin=FVector::ZeroVector,MoonAim=FVector::ForwardVector,MoonPreviousPosition=FVector::ZeroVector;
    float MoonFlightSeconds=0.f,MoonSimulationAge=0.f,MoonLoopCooldownSeconds=0.f;
    int32 MoonCaptureFrameCount=46;
    bool bMoonExpiryCaptured=false;
    FQuat MoonInitialRotation=FQuat::Identity;
    FVector MoonInitialScale=FVector::OneVector;
    FVector2D MoonUVSize=FVector2D::ZeroVector,MoonPreviousUV=FVector2D::ZeroVector;
    int32 MoonPreviousFrame=INDEX_NONE;
    TMap<int32,FVector2D> MoonFrameUVs;
    TWeakObjectPtr<ARogueProjectile> MoonProjectile;
    FString Folder,CurrentShot;
    TArray<FString> Checks,Shots;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    void Check(bool Passed,const FString& Description);
    void Prepare(ARogueGameMode* Game);
    void CheckEmberFrame();
    void PrepareMoon(ARogueGameMode* Game);
    void CheckMoonFrame();
    void FreezePresentation();
    void Finish();
};
