#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueQuests.h"
#include "RogueQuestTracker.generated.h"
class ARogueGameMode;
class ARogueEnemy;

/** Automatic observation of actual run values, with no quest acceptance state. */
UCLASS()
class PROJECTROGUE_API URogueQuestTracker : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    static void RecordEnemyDefeat(const UObject* Context,const ARogueEnemy* Enemy);
    static void RecordShieldBreak(const UObject* Context);
    static void RecordDesertDiscovery(const UObject* Context,FName DiscoveryId);
    static void RecordTalosHit(const UObject* Context);
    static void FinishRun(const UObject* Context,bool bVictory);
    static FName ResolveMapId(const ARogueGameMode* Game);
private:
    friend class FRogueQuestTerminalRetryTest;
    FGuid CurrentRun;
    TArray<int64> EnemyCounts;
    TSet<TWeakObjectPtr<const ARogueEnemy>> CountedEnemies;
    float ObserveCountdown=0,FlushCountdown=0;
    int32 MaxActiveSummons=0;
    int32 MaxAcquiredPowers=0;
    bool bFinishing=false,bWon=false;
    TArray<FRogueQuestRunSnapshot> PendingFinals;
    void StartTracking(const ARogueGameMode* Game);
    void ObserveActiveSummons(const ARogueGameMode* Game);
    FRogueQuestRunSnapshot Snapshot(const ARogueGameMode* Game) const;
    bool Submit(ARogueGameMode* Game,bool bFlush,const FRogueQuestRunSnapshot* Recorded=nullptr);
    void QueueFinal(const FRogueQuestRunSnapshot& Recorded);
    bool FlushFinals(ARogueGameMode* Game);
};
