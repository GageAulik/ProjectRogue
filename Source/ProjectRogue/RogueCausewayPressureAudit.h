#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueCausewayPressureAudit.generated.h"
class ARogueGameMode;
class ARogueArena;
class ARogueEnemy;
class URogueProgression;
class FJsonObject;
class FJsonValue;

/** Seeded, bounded ambient-pressure comparison using production actors and terrain. */
UCLASS()
class PROJECTROGUE_API URogueCausewayPressureAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override {return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueCausewayPressureAudit,STATGROUP_Tickables);}
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    TWeakObjectPtr<ARogueArena> Arena;
    TSet<TWeakObjectPtr<ARogueEnemy>> Births;
    TArray<TSharedPtr<FJsonValue>> Results,Checks;
    TArray<double> Timings;
    FString Folder;
    FVector LogicalOrigin=FVector::ZeroVector;
    double Started=0,NearSum=0,VisibleSum=0,OrdinarySum=0;
    int32 Case=0,Step=0,SeedCount=2,Failures=0,Samples=0,Spawned=0,OnscreenBirths=0,GroundFailures=0,RailBirths=0;
    float StartTime=0;
    bool bReady=false,bFinished=false;
    void Check(bool Passed,const FString& Message);
    void Freeze();
    void Prepare(ARogueGameMode* Game);
    void Advance(ARogueGameMode* Game);
    void CompleteCase(ARogueGameMode* Game);
    bool Ordinary(const ARogueGameMode* Game,const ARogueEnemy* Enemy) const;
    bool WriteReport(bool Complete);
    void Finish();
};
