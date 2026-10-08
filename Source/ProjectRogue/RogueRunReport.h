#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RogueTypes.h"
#include "RogueDamage.h"
#include "RogueTelemetryRecording.h"
#include "RogueRunReport.generated.h"

class ARogueGameMode;

enum class ERogueDamageCategory : uint8 { Weapon, Power, Summon, Effect };

struct PROJECTROGUE_API FRogueDamageEntry
{
    FName SourceId;
    FString Name;
    ERogueDamageCategory Category = ERogueDamageCategory::Effect;
    double Damage = 0.0;
    int32 Hits = 0;
    TMap<ERogueDamageType,double> DamageByType;
    TMap<ERogueDamageDelivery,double> DamageByDelivery;
};

struct PROJECTROGUE_API FRogueIncomingHit
{
    FName SourceId;
    FString Name;
    float Damage = 0.f;
    float Time = 0.f;
    bool bFatal = false;
};

struct PROJECTROGUE_API FRogueHealingEntry
{
    FName SourceId;
    FString Name;
    double Life = 0.0;
    int32 Applications = 0;
};

struct PROJECTROGUE_API FRogueRunGearEntry
{
    int32 Slot = INDEX_NONE;
    FString SlotName;
    FRogueItem Item;
    FString Description;
};

struct PROJECTROGUE_API FRogueRunTalentEntry
{
    FName Id;
    FString Name;
    FString Description;
    int32 Rank = 0;
    int32 MaxRank = 1;
    bool bKeystone = false;
};

struct PROJECTROGUE_API FRogueRunPowerEntry
{
    FName Id;
    FString Name;
    FString Deity;
    FString Description;
    int32 Rank = 0;
    int32 MaxRank = 3;
    ERogueRarity Rarity = ERogueRarity::Common;
    bool bRepeatable = false;
    FName ParentId, EvolutionId;
    int32 Improvements = 0;
};

struct FRogueTelemetryBuild
{
    TArray<FRogueRunGearEntry> Equipment;
    TArray<FRogueRunTalentEntry> Talents;
    TArray<FRogueRunPowerEntry> Powers;
    FRogueStats Stats;
    bool bStatsAvailable = false;
};

struct FRoguePowerHistory
{
    FName ParentId, EvolutionId;
    FString EvolutionName;
    float AcquiredAt=-1.f, EvolvedAt=-1.f;
    int64 Improvements=0, ImprovementsAtEvolution=0;
    double BeforeDamage=0., AfterDamage=0.;
    // Minutes are elapsed run time; values are actual enemy Life removed.
    TMap<int32,double> DamageByMinute;
};
struct FRogueBossEngagement
{
    uint32 InstanceId=0;
    FName EnemyId;
    float FirstHitAt=-1.f, DefeatedAt=-1.f;
};

/** Detached values: returning to the sanctuary cannot alter a completed run. */
struct PROJECTROGUE_API FRogueRunSummary
{
    bool bComplete = false;
    bool bVictory = false;
    bool bAbandoned = false;
    FString Outcome;
    FString Version;
    FString Platform;
    FString CompletedUtc;
    FGuid RunId;
    FName MapId;
    int32 Seed = 0;
    FName CharacterId;
    FString CharacterName;
    FName PortraitId;
    float Duration = 0.f;
    int32 Level = 1;
    int32 Kills = 0;
    int32 Obols = 0;
    int64 CharacterExperienceEarned = 0;
    int32 CharacterLevelBefore = 1;
    int32 CharacterLevelAfter = 1;
    double TotalDamage = 0.0;
    double DamageTaken = 0.0;
    double TotalHealing = 0.0;
    TArray<FRogueHealingEntry> Healing;
    int32 WardenHitsTaken = 0;
    int32 AsterionHitsTaken = 0;
    int32 TalosHitsTaken = 0;
    int32 ShieldRingAttempts=0,ShieldRingsSpawned=0;
    float ShieldRingFirstDue=-1.f,ShieldRingLastAttempt=-1.f,ShieldRingLastSpawn=-1.f;
    FString ShieldRingLastResult;
    FString ShieldPincerDelivery;
    TMap<ERogueDamageType,double> DamageByType;
    FString CauseOfDeath;
    FString PrimaryAttackDescription;
    TArray<FRogueDamageEntry> Damage;
    TArray<FRogueIncomingHit> RecentHits;
    TArray<FRogueRunGearEntry> Equipment;
    TArray<FRogueRunTalentEntry> Talents;
    TArray<FRogueRunPowerEntry> Powers;
    TArray<FRoguePowerHistory> PowerHistory;
    TArray<FRogueBossEngagement> BossEngagements;
    TArray<FRogueItem> Loot;
};

/** Run-local telemetry. Never writes a player profile or sends data anywhere. */
UCLASS()
class PROJECTROGUE_API URogueRunReport : public UObject
{
    GENERATED_BODY()
public:
    void BeginRun(const ARogueGameMode* Mode);
    // Preserve resolved fractional Life loss against large boss pools. The
    // existing report/JSON totals already use doubles; schemas remain unchanged.
    void RecordDamage(FName SourceId, double ActualHpLost,ERogueDamageType Type=ERogueDamageType::Physical,
        ERogueDamageDelivery Delivery=ERogueDamageDelivery::None, FName TargetCategory=NAME_None,
        float ShieldDamage=-1.f, float Overkill=-1.f, int32 Critical=-1);
    void RecordIncoming(FName SourceId, float ActualHpLost, float RunTime, bool bFatal);
    void RecordHealing(FName SourceId, float ActualLifeRestored);
    void RecordPowerPurchase(FName ParentId, bool bAcquisition, float RunTime);
    void RecordEvolution(FName ParentId, FName EvolutionId, float RunTime);
    void RecordBossHit(uint32 InstanceId, FName EnemyId, float RunTime, bool bDefeated);
    void FinishRun(const ARogueGameMode* Mode, bool bVictory);
    const FRogueRunSummary& GetSummary() const { return Summary; }
    bool IsFinished() const { return Summary.bComplete; }
    FString BuildReportText() const;
    // A fresh detached JSON tree, available only after final rewards and freezing.
    TSharedPtr<FJsonObject> BuildTelemetryJson() const;
    void RecordChoiceOffers(FName Source, FName RewardId, int32 Generation);
    void RecordUpgrade(FName Id, FName ParentId, int32 OldRank, int32 NewRank,
        ERogueRarity OldRarity, ERogueRarity NewRarity, FName ChoiceSource, FName RewardId, int32 Slot);
    void RecordChoiceAction(FName Action, FName Source, FName RewardId, FName PowerId=NAME_None);
    void RecordMilestone(FName Kind, FName Id, double Value=0., bool bBuildChanged=false);
    void RecordLoot(const FRogueItem& Item);
    static FString DescribeSource(FName SourceId);
    static ERogueDamageCategory SourceCategory(FName SourceId);
    static FString CategoryName(ERogueDamageCategory Category);
    static FName WeaponSource(ERogueWeapon Weapon);
    static FName PowerSource(FName PowerId);
    static FName SummonSource(FName FormationId);
    static FName EffectSource(FName EffectId);
private:
    bool bRecording = false;
    TWeakObjectPtr<const ARogueGameMode> RecordingMode;
    TMap<FName,int32> HistoryBySource;
    FRogueRunSummary Summary;
    FRogueTelemetryRecording Telemetry;
    FRogueTelemetryBuild InitialBuild, FinalBuild;
    TArray<FRogueSanctuaryUpgradeRank> InitialDifficulty;
    int32 DroppedBossEngagements = 0;
    float NextStatSample = 0.f;
    void CaptureBuild(const ARogueGameMode* Mode);
    FRogueTelemetryBuild CaptureTelemetryBuild(const ARogueGameMode* Mode) const;
    void SampleTelemetryStats(const ARogueGameMode* Mode);
};
