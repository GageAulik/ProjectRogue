#pragma once

#include "CoreMinimal.h"
#include "RogueQuests.generated.h"

UENUM()
enum class ERogueQuestMetric : uint8
{
    Descents, Kills, CollectedObols, SurvivalSeconds, RunLevel, Damage, WeaponDamage,
    PowerDamage, SummonDamage, SitesUsed, TrialsCompleted, GearCollected, RareGear,
    NamedGear, DivineSchools, ActiveSummons, ShieldSkeletons, WhirlBats, Archers,
    Elites, Minibosses, WardenVictories, CharacterLevel, FinishedRuns, FruitPicked, FruitResisted, ShieldBreaks,
    // Append only: these indices are persisted in active-run checkpoints.
    DifficultyRanks, AcquiredPowers, DamageTaken, WardenHitsTaken, AsterionHitsTaken,
    TalosVictories, DesertTreasuries, DesertObelisks, DesertVaults, DesertOracles, DesertChampions, TalosHitsTaken,
    AeacusVictories, CausewayBraziers, CausewayAlcoves, CausewayGuardian, CausewayChampions, CausewayScrolls, CausewaySparks, Count
};

enum class ERogueQuestScope : uint8 { BestRun, Cumulative };

struct FRogueQuestRequirement
{
    ERogueQuestMetric Metric=ERogueQuestMetric::Kills;
    int64 Minimum=0,Maximum=MAX_int64;
};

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
    int32 CategoryIndex=0;
    FName DamageSource;
    FName MasteryPowerId;
    int32 MasteryTier=0;
    int32 MinimumSourceSharePercent=0;
    TArray<FRogueQuestRequirement> Requirements;
    // Restrictions are judged on the completed run, never on an early snapshot.
    bool bRequireFinished=false;
};

USTRUCT()
struct FRogueQuestSourceDamage
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName SourceId;
    UPROPERTY(SaveGame) int64 Damage=0;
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
    UPROPERTY(SaveGame) TArray<FRogueQuestSourceDamage> SourceDamage;
    // Old checkpoints have no source/restriction evidence and cannot earn new feats.
    UPROPERTY(SaveGame) bool bHasMasteryTelemetry=false;
    int64 Get(ERogueQuestMetric Metric) const;
    void Set(ERogueQuestMetric Metric,int64 Value);
    int64 GetSourceDamage(FName SourceId) const;
};

USTRUCT()
struct FRogueQuestBoardTile
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName QuestId;
    UPROPERTY(SaveGame) FIntPoint Cell=FIntPoint::ZeroValue;
};

USTRUCT()
struct FRogueQuestBoardState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName BoardId;
    UPROPERTY(SaveGame) int32 LayoutRevision=0;
    UPROPERTY(SaveGame) int32 Seed=0;
    UPROPERTY(SaveGame) FName StarterQuestId;
    UPROPERTY(SaveGame) TArray<FRogueQuestBoardTile> Tiles;
};

/** A logical board fits one seven-by-seven view; its shape never depends on pagination. */
struct FRogueQuestBoardDefinition
{
    FName Id;
    FString Title;
    int32 CategoryIndex=0;
    TArray<FName> QuestIds;
    TArray<FName> StarterQuestIds;
    TArray<FIntPoint> Cells;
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
    // Keep default zero: Unreal omits default-valued fields in older saves.
    UPROPERTY(SaveGame) int32 CatalogRevision=0;
    // Additive account unlock receipts. Old profiles infer Shores from earned quest evidence.
    UPROPERTY(SaveGame) TArray<FName> CompletedExpeditions;
    // Default zero identifies profiles written before persisted board discovery.
    UPROPERTY(SaveGame) int32 BoardRevision=0;
    UPROPERTY(SaveGame) TArray<FRogueQuestBoardState> Boards;
    // Only migration writes these receipts; already visible objectives never become hidden.
    UPROPERTY(SaveGame) TArray<FName> LegacyRevealedQuests;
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
    int32 PowerIconIndex=INDEX_NONE;
    FString UnlockDescription;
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
    /** Validate original receipts before upgrading target values. Never grants a reward. */
    bool MigrateState(FRogueQuestSaveData& State);
    bool IsCompleted(const FRogueQuestSaveData& State,FName Id);
    bool HasExpeditionVictory(const FRogueQuestSaveData& State,FName MapId);
    bool IsKnownExpedition(FName MapId);
    int32 CompletedCount(const FRogueQuestSaveData& State);
    double GetExperienceBonus(const FRogueQuestSaveData& State);
    FString GetExperienceBonusText(const FRogueQuestSaveData& State);
    FName MasteryQuestId(FName PowerId,int32 Tier);
    // Preserve the revision-one discovery topology; current navigation uses metadata.
    constexpr int32 LegacyCategoryCount=7,CategoryCount=8;
    constexpr int32 CurrentCatalogRevision=1;
    constexpr int32 CurrentBoardRevision=2,CurrentLayoutRevision=1;
    constexpr int32 BoardColumns=7,BoardRows=7;
    const TArray<FRogueQuestBoardDefinition>& Boards();
    const FRogueQuestBoardDefinition* Board(int32 CategoryIndex,int32 BoardIndex=0);
    const FRogueQuestBoardDefinition* BoardForQuest(FName QuestId);
    int32 BoardCount(int32 CategoryIndex);
    FIntPoint BoardGrid(const FRogueQuestSaveData& State,FName QuestId);
    FName BoardStarter(const FRogueQuestSaveData& State,FName BoardId);
    TArray<FName> BoardNeighbors(const FRogueQuestSaveData& State,FName QuestId);
    /** Idempotent. Seed zero chooses fresh randomness; nonzero seeds support repeatable fixtures. */
    bool InitializeBoards(FRogueQuestSaveData& State,int32 Seed=0);
    bool ValidateBoards(const FRogueQuestSaveData& State);
    bool IsRevealed(const FRogueQuestSaveData& State,FName Id);
    FRogueQuestPresentation Present(const FRogueQuestSaveData& State,FName Id);
    TArray<FName> Category(int32 Index);
    FName CategoryCharacter(int32 Index);
    FString CategoryTitle(int32 Index);
    /** Discovery links never participate in eligibility or completion. */
    bool ApplySnapshot(FRogueQuestSaveData& State,const FRogueQuestRunSnapshot& Snapshot,TArray<FName>& Completed,int32& Reward);
    TArray<FName> PendingAchievements(const FRogueQuestSaveData& State);
}
