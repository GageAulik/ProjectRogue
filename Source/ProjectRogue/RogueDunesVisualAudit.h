#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueDunesVisualAudit.generated.h"

class ARogueGameMode;
class ARogueArena;
class ARogueHUD;
class ARogueEnemy;
class URogueProgression;
class URogueArtSpriteComponent;
class FJsonObject;

/** Explicit, unattended game-rendered comparisons; never writes a player profile. */
UCLASS()
class PROJECTROGUE_API URogueDunesVisualAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override {return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueDunesVisualAudit,STATGROUP_Tickables);}
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    UPROPERTY() TArray<TObjectPtr<UObject>> WarmAssets;
    TWeakObjectPtr<ARogueArena> Arena;
    int32 Scene=0,Failures=0,Width=0,Height=0;
    double Started=0,PreparedAt=0;
    bool bPrepared=false,bShot=false,bFinished=false,bAssetsWarm=false,bCombatOnly=false,bMotion=false;
    FString Folder;
    TArray<FString> Checks,Shots;
    TArray<TSharedPtr<FJsonObject>> ArtDiagnostics;
    void Check(bool Passed,const FString& Text);
    void Prepare(ARogueGameMode* Game,ARogueHUD* HUD);
    void PrepareCombat(ARogueGameMode* Game);
    void StartMap(ARogueGameMode* Game,FName Map);
    void ClearEnemies(ARogueGameMode* Game);
    bool PrewarmAssets();
    void CaptureArtDiagnostics(ARogueGameMode* Game);
    void DescribeArt(URogueArtSpriteComponent* Art,const FString& Label);
    void Finish();
    // Opt-in motion audit: real combat ticks on a fixed clock, independent of
    // screenshot throughput. Setup is fixture-controlled; attacks are not.
    TArray<TWeakObjectPtr<ARogueEnemy>> MotionActors;
    TArray<TSharedPtr<FJsonObject>> MotionFrames,MotionClips;
    TArray<double> MotionTickCosts;
    TSet<int32> MotionPoses;
    int32 MotionStep=0,MotionFrame=0,MotionClip=0;
    float MotionClock=0.f,MotionDeathClock=-1.f;
    bool bMotionCast=false,bMotionRecovery=false,bMotionRelease=false,bMotionDeath=false;
    bool bMotionPauseChecked=false;
    float MotionMaxAnchorError=0.f;
    float MotionReturnClock=-1.f;
    void TickMotion(ARogueGameMode* Game,ARogueHUD* HUD);
    void PrepareMotion(ARogueGameMode* Game,ARogueHUD* HUD);
    void CaptureMotion(ARogueGameMode* Game);
    void FinishMotionClip(ARogueGameMode* Game);
    void FinishMotion();
};
