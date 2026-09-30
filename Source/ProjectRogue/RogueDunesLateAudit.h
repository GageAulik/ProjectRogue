#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueDunesLateAudit.generated.h"
class ARogueGameMode;
class ARogueEnemy;
class ARogueArena;
class URogueProgression;
class FJsonObject;
class FJsonValue;

/** Opt-in, bounded production-director comparison; never uses the player's profile. */
UCLASS()
class PROJECTROGUE_API URogueDunesLateAudit : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override {return Type==EWorldType::Game;}
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(RogueDunesLateAudit,STATGROUP_Tickables);}
private:
    UPROPERTY() TObjectPtr<URogueProgression> Profile;
    TWeakObjectPtr<ARogueArena> Arena;
    TArray<TSharedPtr<FJsonObject>> Results;
    TArray<TSharedPtr<FJsonValue>> RenderRecords;
    TSharedPtr<FJsonObject> Current;
    TArray<TSharedPtr<FJsonValue>> Samples;
    TArray<FString> Checks,Shots;
    TArray<double> Timings;
    TMap<TWeakObjectPtr<ARogueEnemy>,float> Births;
    TSet<TWeakObjectPtr<ARogueEnemy>> Entered;
    TArray<TWeakObjectPtr<ARogueEnemy>> VisualActors;
    FString Folder;
    FVector Origin=FVector::ZeroVector;
    double Started=0,CaseStarted=0,ShotAt=0;
    int32 Case=0,Step=0,Failures=0,SeedCount=2,Scene=0,FirstCase=0,CaseEnd=8;
    int32 PeakTotal=0,PeakOrdinary=0,PeakVisible=0,PeakNear=0,PeakVariants=0,Spawned=0,EnteredCount=0,GroundFailures=0,OnscreenBirths=0;
    float LastArrival=900.f,MaxArrivalGap=0,ChampionAt=-1,PincerAt=-1,BossAt=-1,CameraWidth=1500;
    bool bReady=false,bFinished=false,bRender=false,bShot=false;
    void Check(bool Passed,const FString& Message);
    void Freeze();
    void Prepare(ARogueGameMode* Game);
    void Advance(ARogueGameMode* Game);
    void Sample(ARogueGameMode* Game);
    void CompleteCase(ARogueGameMode* Game);
    bool Ordinary(const ARogueGameMode* Game,const ARogueEnemy* Enemy) const;
    void PrepareVisual(ARogueGameMode* Game);
    void AdvanceVisual(ARogueGameMode* Game,float Seconds);
    void TickVisual(ARogueGameMode* Game,double Now);
    bool WriteReport(bool bComplete);
    void Finish();
};
