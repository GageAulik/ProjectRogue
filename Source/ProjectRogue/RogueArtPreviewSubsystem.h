#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueArtPreviewSubsystem.generated.h"

class ARogueGameMode;
class AActor;
class ARogueEnemy;
class ARoguePlayerController;
class ARogueHUD;
class ARogueSpiritFlock;
class URogueArtSpriteComponent;
class URogueProgression;
class URogueArtPreviewCharacterComponent;

/** Opt-in playable art study. Its actors, progression and controls are transient. */
UCLASS()
class PROJECTROGUE_API URogueArtPreviewSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual void Deinitialize() override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueArtPreview,STATGROUP_Tickables); }
    static bool IsRequested();
    static bool IsPreviewWorld(const UWorld* World);
    bool IsReady() const { return bReady; }
    bool IsObliqueCamera() const { return bOblique; }
    FRotator GetCameraRotation() const;
    FVector GetViewRight() const;
    FVector GetViewUp() const;
    FVector ResolveMovement(const FVector& From,const FVector& To,float Radius) const;
    void HandleInput(ARoguePlayerController* Controller,float DeltaTime);
    void DrawHUD(ARogueHUD* HUD);
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    UPROPERTY() TObjectPtr<AActor> Room;
    UPROPERTY() TObjectPtr<ARogueEnemy> SparringEnemy;
    UPROPERTY() TObjectPtr<ARogueSpiritFlock> Flock;
    UPROPERTY() TObjectPtr<URogueArtSpriteComponent> Floor;
    UPROPERTY() TObjectPtr<URogueArtSpriteComponent> Arch;
    UPROPERTY() TObjectPtr<URogueArtPreviewCharacterComponent> HeroStudy;
    UPROPERTY() TArray<TObjectPtr<AActor>> HiddenActors;
    TArray<FVector> Pillars;
    bool bReady=false,bOblique=true,bManualAim=false,bAudit=false,bFinished=false,bAuditShot=false;
    int32 BirdRank=1,Respawns=0,Stage=0,Failures=0;
    float Elapsed=0.f,StageTime=0.f,RespawnDelay=0.f,ResetDelay=0.f;
    float InitialRadius=0.f;
    float CameraWidth=1500.f;
    FVector2D InitialBirdSize=FVector2D::ZeroVector;
    FVector AuditMoveStart=FVector::ZeroVector;
    TArray<FVector> AuditPillarPositions;
    double WallStarted=0.;
    FString OutputFolder;
    TArray<FString> Checks,Shots,ProtectedRoots;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void InitializeScene(ARogueGameMode* Game);
    void BuildRoom();
    void ResetScene();
    void SpawnSparringEnemy();
    void SetBirdRank(int32 Rank);
    void SetCamera(bool Oblique);
    void UpdateArchitecture();
    void TickAudit(float DeltaTime);
    void CheckArchitectureProjection(const FString& CaptureName);
    void Check(bool Passed,const FString& Name);
    void ProtectPlayerFiles();
    void FinishAudit();
    bool Shot(const FString& Name);
};
