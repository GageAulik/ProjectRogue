#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueRefinementValidationSubsystem.generated.h"

class ARogueGameMode;
class ARogueHUD;
class ARogueArena;
class URogueProgression;
class URogueArtSpriteComponent;
class ARogueEnemy;
class ARogueSummon;
class UTexture2D;
class UMaterialInterface;

/** Opt-in rendered presentation checks using an explicit transient profile. */
UCLASS()
class PROJECTROGUE_API URogueRefinementValidationSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueRefinementValidation,STATGROUP_Tickables); }
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    struct FAnimationSample { TWeakObjectPtr<URogueArtSpriteComponent> Sprite; int32 Frame=INDEX_NONE; };
    struct FLobbySample
    {
        TWeakObjectPtr<URogueArtSpriteComponent> Sprite;
        TWeakObjectPtr<UTexture2D> Texture;
        TWeakObjectPtr<UMaterialInterface> Material;
    };
    int32 Stage=0,School=0,Failures=0,MaximumEnemies=0,MaximumVFX=0,StressFrames=0;
    int32 VFXAcceptedBefore=0,VFXFramesBefore=0,VFXActiveBefore=0,SanctuaryPieces=0,InitialRebases=0,InitialStreamPieces=0;
    FIntPoint ReturnChunk=FIntPoint::ZeroValue;
    TWeakObjectPtr<ARogueEnemy> BarEnemy;
    TWeakObjectPtr<ARogueSummon> BarAlly;
    float HeroBarRatio=0,EnemyBarRatio=0,AllyBarBefore=0,AllyBarDrained=0,AllyBarDamaged=0,AllyLifetimeBefore=0;
    int32 LobbyVisit=0;
    TArray<FLobbySample> LobbySamples;
    float Elapsed=0,StageTime=0,InterfaceScale=1,ShotHoldUntil=0,StressSpawnAt=0,FrozenTime=0;
    double StartedSeconds=0;
    uint64 StartedFrame=0;
    bool bFinished=false,bStress=false;
    FDateTime StartedUtc;
    FString OutputFolder;
    TArray<FString> Checks,Shots;
    TArray<float> FrameTimes;
    TArray<FAnimationSample> AmbientFrames;
    TMap<FString,TArray<uint8>> ProtectedFiles;
    TSet<FString> AbsentFiles;
    void Check(bool Passed,const FString& Name);
    void Advance();
    bool Wait(float Seconds) const;
    bool Shot(const FString& Name);
    void ProtectPlayerFiles();
    FString InventoryFingerprint() const;
    void CheckItemArt();
    void ShowEquipment(ARogueGameMode* Game,ARogueHUD* HUD,FName Character);
    void CheckTree(ARogueHUD* HUD,bool bFull);
    bool BuyPath(int32 Index);
    void OpenTree(ARogueGameMode* Game,ARogueHUD* HUD,FName Character,FName Keystone);
    void FocusTalent(ARogueHUD* HUD,FName Id);
    void SnapshotAmbient();
    void CheckAmbient(bool bShouldAdvance,const FString& Name);
    void SetupCards(ARogueGameMode* Game,ARogueHUD* HUD,int32 SchoolIndex);
    void CheckCardTargets(ARogueHUD* HUD);
    void EmitSchoolGallery(ARogueGameMode* Game,int32 SchoolIndex);
    void CheckVFXMappings();
    void SnapshotLobby();
    void CheckLobby(const FString& Context);
    void MoveToLobbyStation(ARogueGameMode* Game);
    void CheckLobbyStation();
    void CheckFonts(ARogueHUD* HUD,const FString& Context);
    void Finish();
};
