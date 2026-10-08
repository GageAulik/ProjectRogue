#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueEnvironmentAuditSubsystem.generated.h"

class ARogueGameMode;
class ARogueArena;
class ARoguePlayerController;
class URogueArtSpriteComponent;

/** Explicit opt-in integration audit of the real sanctuary and expedition. */
UCLASS()
class PROJECTROGUE_API URogueEnvironmentAuditSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueEnvironmentAudit,STATGROUP_Tickables); }
private:
    bool bReady=false,bFinished=false,bShot=false;
    int32 Stage=0,Failures=0,StationIndex=0,SeedIndex=0,ArchitectureViewIndex=0;
    int32 OriginalSeed=0,OriginalRebases=0;
    float Elapsed=0,StageTime=0,InitialOpacity=0,OccludedOpacity=0,SavedRunTime=0,SavedReadingScale=1.f;
    int64 SavedExperience=0;
    int32 SavedExperienceForNext=0,SavedLevel=1;
    double WallStarted=0;
    double LastTickWall=0,CombatAverageFPS=0,CombatP95Milliseconds=0;
    TArray<double> CombatFrameMilliseconds;
    FString SceneryTimingRecord=TEXT("{}");
    FVector LobbyStart=FVector::ZeroVector,MoveStart=FVector::ZeroVector;
    FVector RiverCenter=FVector::ZeroVector,RiverStart=FVector::ZeroVector,RiverEnd=FVector::ZeroVector,RiverReturnLogical=FVector::ZeroVector;
    FVector2D RiverScreenInput=FVector2D::ZeroVector;
    FString RiverCrossingRecord=TEXT("{}");
    FIntPoint OriginalChunk=FIntPoint::ZeroValue;
    uint32 OriginalSignature=0;
    TWeakObjectPtr<URogueArtSpriteComponent> AmbientWitness;
    TWeakObjectPtr<URogueArtSpriteComponent> OcclusionWitness;
    TWeakObjectPtr<URogueArtSpriteComponent> ArchitectureWitness;
    FVector2D AmbientInitialUV=FVector2D::ZeroVector;
    TArray<FVector> ArchitecturePositions;
    bool bAmbientAdvanced=false;
    FVector OcclusionStartPosition=FVector::ZeroVector,ObjectiveCenter=FVector::ZeroVector;
    TSet<uint32> SeedSignatures;
    TMap<FIntPoint,FVector> SitePositions;
    TArray<FString> Checks,Shots,ProtectedRoots,HUDDiagnostics;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    FString OutputFolder;
    void Check(bool Passed,const FString& Name);
    void ProtectPlayerFiles();
    void Finish();
    void Next(int32 NextStage);
    void Screenshot(const FString& Name);
    void CheckPresentation(ARogueGameMode* Game,ARogueArena* Arena,const FString& Context);
    void CheckSites(ARogueGameMode* Game,ARogueArena* Arena,bool bRemember);
    void CheckNoLobbyParallax(ARogueArena* Arena,const FString& Context);
    void CheckHUD(ARogueGameMode* Game,ARoguePlayerController* PC,const FString& Context,float ExpectedXP,bool bObjective);
    void PrepareHUDCapture(ARogueGameMode* Game,ARogueArena* Arena);
    void RestoreHUDCapture(ARogueGameMode* Game);
    void SetRiverKeys(ARoguePlayerController* PC,bool bPressed);
};
