#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueFormationAudit.generated.h"
class ARogueGameMode;
class ARogueEnemy;
class URogueSpriteComponent;

/** Opt-in, bounded rendered exercise of the production wave spawner and movement. */
UCLASS()
class PROJECTROGUE_API URogueFormationAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(RogueFormationAudit,STATGROUP_Tickables); }
private:
    int32 Stage=0,Failures=0,MissingSlot=INDEX_NONE,ArrivalShots=0;
    double Started=0,StageStarted=0;
    bool bPrepared=false,bShotPending=false,bFinished=false;
    FString Folder,Samples,SpriteSamples;
    TArray<FString> Checks,Shots;
    TArray<TWeakObjectPtr<ARogueEnemy>> Wave;
    TMap<int32,FVector> InitialPositions;
    FVector Center=FVector::ZeroVector;
    float InitialRadius=0.f;
    void Check(bool Passed,const FString& Description);
    void Advance();
    bool Shot(const FString& Name);
    void ClearScene(ARogueGameMode* Mode);
    void CaptureWave(ARogueGameMode* Mode);
    void Simulate(ARogueGameMode* Mode,float Seconds);
    void Sample(const FString& Name);
    void SampleSprite(const FString& Name,URogueSpriteComponent* Sprite);
    void Finish();
};
