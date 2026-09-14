#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueChronicleValidationSubsystem.generated.h"

class ARogueGameMode;
class AActor;
class ARogueHUD;
class URogueProgression;

/** Explicit synthetic rendering/telemetry fixtures. Normal-rule playthroughs use RogueBalance. */
UCLASS()
class PROJECTROGUE_API URogueChronicleValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueChronicleValidation,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    int32 Stage=0,Failures=0,Character=0,SummaryTab=0,SummaryPage=0,BossPhase=1;
    uint64 PreparedFrame=0;
    float Elapsed=0.f,StageTime=0.f,InterfaceScale=1.f,ShotHoldUntil=0.f;
    double WallStart=0.0;
    bool bFinished=false,bActionReady=false,bClipboardCaptured=false;
    FDateTime StartedUtc;
    FString OutputFolder,FrozenReport,OriginalClipboard;
    TArray<FString> Checks,Shots;
    TMap<FString,int32> CheckIndices;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    TArray<TWeakObjectPtr<AActor>> GalleryActors;
    TWeakObjectPtr<class ARogueEnemy> PursuedEnemy;
    TArray<double> StressFrameMilliseconds;
    double StressLastWall=0.0,StressStartedWall=0.0;
    int32 StressMinEnemies=MAX_int32,StressMaxEnemies=0,StressMaxProjectiles=0,StressMaxAllies=0,StressMaxXP=0;
    void TickPursuit(float DeltaTime,ARogueGameMode* Game,ARogueHUD* HUD);
    void TickWayfarer(float DeltaTime,ARogueGameMode* Game,ARogueHUD* HUD);
    void TickPanAudit(float DeltaTime,ARogueGameMode* Game,ARogueHUD* HUD);
    void TickSilverVolleyCards(float DeltaTime,ARogueGameMode* Game,ARogueHUD* HUD);
    float PanSmallRadius=0.f,PanBasePrimaryRange=0.f;
    uint32 PanShrineCoverage=0;
    int32 WayfarerSchool=0,WayfarerPage=0,WayfarerPages=1,WayfarerKillsBefore=0,WayfarerTargets=0;
    TWeakObjectPtr<class ARoguePickup> WayfarerBolt;
    void ClearGallery();
    void Check(bool bPassed,const FString& Name);
    void Advance();
    void Settle();
    bool Settled() const;
    bool Shot(const FString& Name);
    bool Click(ARogueHUD* HUD,FName Name);
    void ProtectPlayerFiles();
    void StartFixture(ARogueGameMode* Game,FName CharacterId);
    void ClearCombatants(ARogueGameMode* Game);
    void CheckActualAttribution(ARogueGameMode* Game);
    void PrepareSummary(ARogueGameMode* Game,int32 CharacterIndex);
    void CheckSummary(ARogueGameMode* Game,const FString& Context);
    void Finish();
};
