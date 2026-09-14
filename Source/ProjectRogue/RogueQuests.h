#pragma once

#include "CoreMinimal.h"
#include "RogueQuests.generated.h"

UENUM()
enum class ERogueQuestMetric : uint8
{
    Descents, Kills, CollectedObols, SurvivalSeconds, RunLevel, Damage, WeaponDamage,
    PowerDamage, SummonDamage, SitesUsed, TrialsCompleted, GearCollected, RareGear,
    NamedGear, DivineSchools, ActiveSummons, ShieldSkeletons, WhirlBats, Archers,
    Elites, Minibosses, WardenVictories, CharacterLevel, FinishedRuns, FruitPicked, FruitResisted, ShieldBreaks, Count
};

enum class ERogueQuestScope : uint8 { BestRun, Cumulative };

/** Stable catalog identities are shared with the local and future platform adapter. */
struct FRogueQuestDefinition
{
    FName Id, MapId, CharacterId, Icon, AchievementId;
    FString Title, Description, Story;
    ERogueQuestMetric Metric=ERogueQuestMetric::Kills;
    ERogueQuestScope Scope=ERogueQuestScope::BestRun;
    int64 Target=1;
    int32 ObolReward=5;
    bool bInitiallyRevealed=false;
    FVector2D Grid=FVector2D::ZeroVector;
    TArray<FName> DiscoveryLinks;
};

USTRUCT()
struct FRogueQuestProgress
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName Id;
    UPROPERTY(SaveGame) int64 Progress=0;
    UPROPERTY(SaveGame) bool bCompleted=false;
    UPROPERTY(SaveGame) bool bRewarded=false;
};

USTRUCT()
struct FRogueQuestRunSnapshot
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGuid RunId;
    UPROPERTY(SaveGame) FName MapId;
    UPROPERTY(SaveGame) FName CharacterId;
    UPROPERTY(SaveGame) TArray<int64> Values;
    UPROPERTY(SaveGame) bool bFinished=false;
    int64 Get(ERogueQuestMetric Metric) const;
    void Set(ERogueQuestMetric Metric,int64 Value);
};

USTRUCT()
struct FRogueQuestSaveData
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TArray<FRogueQuestProgress> Progress;
    UPROPERTY(SaveGame) FRogueQuestRunSnapshot ActiveRun;
    UPROPERTY(SaveGame) TArray<FGuid> RecordedRuns;
    // Platform delivery is separate from the one-time local reward receipt.
    UPROPERTY(SaveGame) TArray<FName> DeliveredAchievements;
};

/** Only this projection should reach the journal. Hidden metadata stays absent. */
struct FRogueQuestPresentation
{
    FName Id, Icon;
    FString Title, Description, Story;
    bool bRevealed=false,bCompleted=false;
    int64 Progress=0,Target=0;
    int32 ObolReward=0;
    bool bCumulative=false;
    FVector2D Grid=FVector2D::ZeroVector;
};

class IRogueAchievementSink
{
public:
    virtual ~IRogueAchievementSink()=default;
    /** Return true only after the platform has accepted this stable achievement. */
    virtual bool Unlock(FName AchievementId)=0;
};

namespace RogueQuests
{
    const TArray<FRogueQuestDefinition>& Catalog();
    const FRogueQuestDefinition* Find(FName Id);
    bool IsValidState(const FRogueQuestSaveData& State);
    bool IsRevealed(const FRogueQuestSaveData& State,FName Id);
    FRogueQuestPresentation Present(const FRogueQuestSaveData& State,FName Id);
    TArray<FName> Category(int32 Index);
    FName CategoryCharacter(int32 Index);
    FString CategoryTitle(int32 Index);
    /** Discovery links never participate in eligibility or completion. */
    bool ApplySnapshot(FRogueQuestSaveData& State,const FRogueQuestRunSnapshot& Snapshot,TArray<FName>& Completed,int32& Reward);
    TArray<FName> PendingAchievements(const FRogueQuestSaveData& State);
}
