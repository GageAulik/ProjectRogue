#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RogueTypes.h"
#include "RoguePowerAscensionRuntime.h"
#include "RogueDivinity.generated.h"

class ARogueGameMode;
class AActor;
class ARogueEnemy;
class ARogueSpiritFlock;
class ARogueRimeWardVisual;
class ARoguePickup;
class ARogueArena;
struct FRogueProjectileOptions;

/** Acquisition category, not whether an effect requires a button press. */
enum class ERoguePowerCategory : uint8 { Power, Passive, PowerUpgrade, WeaponUpgrade };
/** Scrolls acquire new powers; levels improve the weapon, passives and owned powers. */
enum class ERogueChoiceSource : uint8 { LevelUp, PowerScroll };

struct FRoguePanStoneSnapshot
{
    FVector Position=FVector::ZeroVector;
    bool bReady=false;
    float RechargeRemaining=0.f;
    int32 ActiveContacts=0;
};
struct FRogueThornVineSnapshot
{
    FVector Start=FVector::ZeroVector,End=FVector::ZeroVector,Target=FVector::ZeroVector;
    float Progress=0.f;
    bool bBranch=false;
};
struct FRogueCinderTrailProfile
{
    float Radius=0.f, Spacing=0.f, Lifetime=0.f, DamagePerTick=0.f, TickInterval=.5f, BurningDPS=0.f;
};
struct FRogueMoonScytheProfile
{
    static constexpr float BaseCooldown=2.8f;
    float Radius=55.f, TravelRange=520.f, Speed=420.f, Damage=0.f, Cooldown=BaseCooldown;
    float AnimationFramesPerSecond=16.f;
    int32 ProjectileCount=1;
    float SpreadDegrees=0.f;
    bool bReturnToPlayer=false;
};
struct FRogueCinderPatchSnapshot
{
    FVector Position=FVector::ZeroVector;
    float Radius=0.f, Age=0.f, Lifetime=0.f;
};
struct FRoguePanSnapshot
{
    float BirdRadius=0.f;
    float BirdTickRemaining=0.f;
    float StoneOrbitRadius=0.f;
    float StoneOrbitDegreesPerSecond=0.f;
    int32 BirdPulseCount=0;
    int32 ThornCastCount=0;
    int32 StoneImpactCount=0;
    int32 ActiveVineCasts=0;
    TArray<FRoguePanStoneSnapshot> Stones;
    TArray<FRogueThornVineSnapshot> Vines;
};

/** Run-owned powers. Rank and quality are independent; all effect scaling lives here. */
UCLASS()
class PROJECTROGUE_API URogueDivinity : public UObject
{
    GENERATED_BODY()
public:
    void Initialize(ARogueGameMode* InMode);
    void Reset();
    void Tick(float DeltaSeconds);
    void ApplyWorldOffset(const FVector& Offset);
    float GetPanRadiusMultiplier() const;
    float GetBirdSwarmRadius() const;
    float GetStoneWardOrbitSpeed() const;
    void ResetStoneContactHistoryForEnemy(ARogueEnemy* Enemy);
    int32 GetStoneWardCount() const;
    int32 GetThornlashRayCount() const;
    float GetThornlashReach() const;
    FRoguePanSnapshot GetPanSnapshot() const;
    FRogueCinderTrailProfile GetCinderTrailProfile(int32 Rank=INDEX_NONE,ERogueRarity Rarity=ERogueRarity::Common) const;
    FRogueMoonScytheProfile GetMoonScytheProfile(int32 Rank=INDEX_NONE,ERogueRarity Rarity=ERogueRarity::Common) const;
    TArray<FRogueCinderPatchSnapshot> GetCinderTrailSnapshot() const;
    ARogueSpiritFlock* GetSpiritFlock() const;
    void ApplyStats(FRogueStats& Stats) const;
    void ConfigurePrimaryProjectile(FRogueProjectileOptions& Options) const;
    FName GetPrimaryVFXPower() const;
    void OnPrimaryVolley(FVector Direction, int32 VolleyNumber);
    void OnPrimaryHit(ARogueEnemy* Enemy, float Damage, bool bCritical);
    void OnHeroDodge(FVector Start, FVector End);
    void OnHeroDamaged(float Damage);
    float ModifyIncomingDamage(float Damage);
    float GetRimeWardRechargeDuration() const;
    bool IsRimeWardReady() const;
    float GetRimeWardRechargeRemaining() const;
    ARogueRimeWardVisual* GetRimeWardVisual() const;
    void OnEnemyKilled(FVector Location, bool bBleeding, bool bHexed, bool bSummon);
    static const TArray<FRogueBoonDefinition>& GetDefinitions();
    static const TArray<FString>& GetSchoolNames();
    static int32 FindPower(FName Id);
    static constexpr int32 MaximumAcquiredPowers = 6;
    static ERoguePowerCategory GetCategory(FName Id);
    static FName GetPowerParent(FName Id);
    static FName GetWeaponPowerId(ERogueWeapon Weapon);
    static float GetMoonlitRenewalRegeneration(int32 Rank,ERogueRarity Rarity);
    static FString GetWeaponPowerName(ERogueWeapon Weapon);
    static FString GetCategoryName(FName Id);
    static FName GetMasteryRequirement(FName Id);
    int32 GetAcquiredPowerCount() const;
    TArray<FName> GetAcquiredPowerIds() const;
    FString DescribeWeaponPower() const;
    FString GetRequirementText(int32 Index) const;
    float GetPowerDamageMultiplier(FName Id) const;
    /** Summon formations receive their own specialization, never independent-power talent damage. */
    float GetSummonPowerDamageMultiplier(FName Id) const;
    float GetPowerTempoMultiplier(FName Id) const;
    // Run-local investment is separate from the three improvements needed for Evolution.
    double GetPowerCadenceInvestment(FName Id,FName OverrideId=NAME_None,int32 OverrideRank=0,ERogueRarity OverrideRarity=ERogueRarity::Common) const;
    int64 GetPowerCadenceImprovementCount(FName Id) const;
    float GetPowerTempoMultiplierAt(FName Id,FName OverrideId,int32 OverrideRank,ERogueRarity OverrideRarity) const;
    float GetPowerInterval(FName Id,float BasePeriod,FName OverrideId=NAME_None,int32 OverrideRank=0,ERogueRarity OverrideRarity=ERogueRarity::Common) const;
    float GetPowerCadenceSeconds(FName Id,FName OverrideId=NAME_None,int32 OverrideRank=0,ERogueRarity OverrideRarity=ERogueRarity::Common) const;
    FString GetPowerCadenceLabel(FName Id) const;
    float GetPowerAreaMultiplier(FName Id) const;
    float GetPowerUpgradeValue(FName Parent,FName Stat) const;
    float GetPowerBaseDamage(FName Parent,float LegacyCommonRankGrowth=1.f) const;
    float GetPowerBaseDamageAt(FName Parent,int32 Rank,ERogueRarity Rarity,float LegacyCommonRankGrowth=1.f) const;
    static float QualityMultiplier(ERogueRarity Rarity);
    static int32 SilverVolleyAttacksPerRank(ERogueRarity Rarity);
    int32 GetSilverVolleyAttackBonus() const;
    int32 PreviewSilverVolleyAttackBonus(int32 NextRank, ERogueRarity NextQuality) const;
    // Call before rank/quality mutation, including quality-only promotions.
    void RecordSilverVolleyAcquisition(int32 OldRank, ERogueRarity OldQuality, int32 NextRank, ERogueRarity NextQuality);
    int32 GetRank(FName Id) const;
    ERogueRarity GetRarity(FName Id) const;
    float GetValue(FName Id) const;
    bool HasEvolution(FName Parent,const TCHAR* Key) const;
    FString DescribePower(int32 Index) const;
    FString DescribeChoice(int32 ChoiceSlot) const;
    FString DescribeEffect(int32 Index) const;
    bool IsEligible(int32 Index) const;
    bool IsEligibleForChoice(int32 Index, ERogueChoiceSource Source) const;
    int32 GetNextRank(int32 Index) const;
    bool HasMeaningfulUpgrade(int32 Index,ERogueRarity OfferedRarity) const;
    void GenerateChoices(ERogueChoiceSource Source=ERogueChoiceSource::LevelUp, FName RewardId=NAME_None);
    ERogueChoiceSource GetChoiceSource() const { return ChoiceSource; }
    FName GetChoiceRewardId() const { return ChoiceRewardId; }
    // Keep the exact scroll draft when its menu is dismissed, without acquiring it.
    void SuspendChoices();
    bool AcquireChoice(int32 ChoiceSlot);
    // Explicit descent reset. Ordinary effect resets and level-up generation never refill charges.
    void StartRunChoices();
    // Evolution is earned by three committed improvements, independently of rank/rarity.
    int32 GetEvolutionImprovementCount(FName PowerId) const;
    bool IsEvolutionEligible(FName PowerId) const;
    TArray<FName> GetEligibleEvolutionPowers() const;
    FString GetEvolutionProgressText(FName ChoiceId,bool bPreview=false) const;
    FName GetAscensionId(FName PowerId) const;
    int32 GetAscensionBranch(FName PowerId) const;
    const FRoguePowerAscensionRuntime& GetAscensionRuntime() const { return AscensionRuntime; }
    FRoguePowerAscensionRuntime& GetAscensionRuntime() { return AscensionRuntime; }
    int32 GetDivineSparkCount() const { return DivineSparkCount; }
    int32 GetUnfundedEvolutionPowerCount() const;
    bool CanCollectDivineSpark(int64 RewardId) const;
    void RefreshDivineSparkAvailability();
    void RefreshDivineSparkPresentation();
    bool IsEvolutionChoiceRequired() const { return bEvolutionChoiceRequired; }
    bool TryAscend(FName EvolutionId);
    void StartDivineSpark();
    bool CollectDivineSpark(int64 RewardId,ARoguePickup* Collector);
    bool GetDivineSparkMarker(FVector& OutPosition,int32 Index=0) const;
    bool GetDivineSparkRoute(TArray<FVector>& OutLocalPoints,int32 Index=0) const;
    int64 GetDivineSparkRewardId(int32 Index=0) const;
    ARoguePickup* GetDivineSparkActor(int32 Index=0) const;
    int32 GetDivineSparkRewardCount() const { return DivineSparkRecords.Num(); }
    int32 GetCollectedDivineSparkCount() const;
    bool IsDivineSparkGuard(ARogueEnemy* Enemy) const;
    bool RecordDivineSparkGuardDefeat(ARogueEnemy* Enemy);
    bool IsDivineSparkUnsealed(int32 Index=0) const;
    int32 GetDivineSparkDefendersRemaining(int32 Index=0) const;
    void ApplyDivineSparkWorldOffset(const FVector& Offset,bool bWorldShift);
    FString GetEvolutionNotice() const;
    void TickEvolutionNotice(float DeltaSeconds);
    static constexpr int64 DivineSparkMarkerId=-9002;
    static constexpr int64 GetDivineSparkMarkerId(int32 Index) { return DivineSparkMarkerId-Index; }
    int32 GetChoiceCharges(FName Id) const;
    FString GetRerollChoicesReason() const;
    FString GetBanishChoiceReason(int32 ChoiceSlot) const;
    FString GetLockChoiceReason(int32 ChoiceSlot) const;
    bool RerollChoices();
    bool BanishChoice(int32 ChoiceSlot);
    bool LockChoice(int32 ChoiceSlot);
    bool IsChoiceLocked(int32 ChoiceSlot) const;
    bool IsPowerBanished(FName Id) const { return BanishedPowers.Contains(Id); }
    int32 GetOfferedRank(int32 ChoiceSlot) const;
    float GetCooldownRemaining(FName Id) const;
    float GetGuardRemaining() const { return GuardRemaining; }
    float GetSlipstreamRemaining() const { return SlipstreamRemaining; }
    int32 GetSoulCount() const { return Souls; }
    // Run-local, source-scoped vulnerability. "Summon" matches summon damage
    // only; no weapon source inherits power or summon upgrades.
    void MarkEvolutionTarget(FName SourceId,ARogueEnemy* Target,float Duration,float DamageBonus);
    float GetEvolutionTargetDamageMultiplier(FName SourceId,const ARogueEnemy* Target) const;
    // Captures one source-side Power hit for the shared delayed, damage-only
    // Echo. Same-frame multi-target impacts coalesce into one bounded event;
    // later impacts keep their own delay and still repeat at most once.
    void QueuePowerHitEcho(ARogueEnemy* Target,const FRogueDamageHit& RootHit);
private:
    friend struct FRoguePowerAscensionRuntime;
    FRoguePowerAscensionRuntime AscensionRuntime;
    FName ResolveEvolutionParent(FName ChoiceId) const;
    void RecordEvolutionImprovement(FName ChoiceId,int32 OldRank);
    void ResetAscensionState();
    void TickDivineSpark(float DeltaSeconds);
    bool PlaceDivineSpark(int32 Index=0);
    void TickDivineSparkGuards(int32 Index,bool bNear);
    FVector SparkToLogical(const FVector& Position) const;
    FVector SparkToLocal(const FVector& Position) const;
    FString DescribeChoiceEffect(int32 ChoiceSlot) const;
    TMap<FName,int32> EvolutionImprovements;
    TMap<FName,double> PowerCadenceInvestment;
    TMap<FName,int64> PowerCadenceImprovements;
    TMap<FName,double> TriggerCadenceCredit;
    FName ResolveCadenceParent(FName ChoiceId) const;
    double GetCadencePurchaseGain(FName ChoiceId,int32 NextRank,ERogueRarity NextRarity) const;
    void RecordPowerCadenceImprovement(FName ChoiceId,int32 NextRank,ERogueRarity NextRarity);
    TMap<FName,FName> ChosenAscensions;
    TArray<FString> EvolutionNotices;
    float EvolutionNoticeRemaining=0.f;
    int32 DivineSparkCount=0;
    bool bEvolutionChoiceRequired=false;
    struct FDivineSparkRecord
    {
        int64 Id=0;
        bool bPlaced=false,bCollected=false,bGuardNoticeShown=false,bUnsealed=false;
        struct FGuard
        {
            TWeakObjectPtr<ARogueEnemy> Actor;
            FVector LogicalPosition=FVector::ZeroVector,HomeLogicalPosition=FVector::ZeroVector;
            float Health=0.f,MaxHealth=0.f,Shield=0.f,MaxShield=0.f;
            bool bSpawned=false,bDefeated=false;
        };
        TArray<FGuard> Guards;
        FVector LogicalPosition=FVector::ZeroVector;
        TArray<FVector> LogicalRoute;
        TWeakObjectPtr<ARoguePickup> Actor;
    };
    TArray<FDivineSparkRecord> DivineSparkRecords;
    int64 NextDivineSparkRewardId=1;
    bool bDivineSparkStarted=false;
    float SparkRefreshCountdown=0.f;
    FVector SparkSpawnLogical=FVector::ZeroVector,SparkEngineOffset=FVector::ZeroVector;
    UPROPERTY(Transient) TWeakObjectPtr<ARogueArena> SparkArena;
    friend class FRoguePowerAscensionStateTest;
    friend class FRoguePowerAscensionWorldTest;
    friend class FRogueCausewaySparksTest;
    friend class FRogueAscensionCompanionTest;
    friend class FRogueHoundAscensionRecoveryTest;
    friend class FRogueOverdriveCompanionTest;
    friend class FRogueAscensionDeliveryTest;
    friend class FRogueAscensionUnleashedTest;
    friend class FRogueThornAscensionBudgetTest;
    friend class FRogueAscensionBalanceTest;
    friend class URogueAscensionAudit;
    friend class URogueUnifiedUIAuditSubsystem;
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    UPROPERTY(Transient) TWeakObjectPtr<ARogueSpiritFlock> SpiritFlock;
    UPROPERTY(Transient) TWeakObjectPtr<ARogueRimeWardVisual> RimeWardVisual;
    TMap<FName,float> Timers;
    TMap<FName,float> PresentedValues;
    // Run-local grants, one immutable count per acquired rank; never written to a save.
    TArray<int32> SilverVolleyRankGrants;
    struct FLockedBlessingOffer
    {
        FName PowerId;
        int32 Rank = 0;
        ERogueRarity Rarity = ERogueRarity::Common;
        int32 LastGeneration = 0;
        ERogueChoiceSource Source = ERogueChoiceSource::LevelUp;
    };
    TArray<FLockedBlessingOffer> LockedOffers;
    TSet<FName> BanishedPowers;
    TMap<FName,int32> ChoiceCharges;
    int32 ChoiceGeneration = 0;
    int32 SourceGenerations[2] = {0,0};
    ERogueChoiceSource ChoiceSource = ERogueChoiceSource::LevelUp;
    FName ChoiceRewardId;
    struct FScrollChoiceDraft
    {
        TArray<int32> Choices;
        TArray<ERogueRarity> Rarities;
        int32 Generation=0;
    };
    TMap<FName,FScrollChoiceDraft> ScrollChoiceDrafts;
    void CacheScrollDraft();
    float GetPowerCooldownMultiplierAt(FName OverrideId,int32 OverrideRank) const;
    bool CanFillPowerSlotsAfterBanish(FName Id) const;
    void GenerateChoiceSet(const TSet<int32>& PreservedPowers, bool bPreferDifferent);
    FString GetChoiceActionReason(int32 Slot, FName ChargeId) const;
    friend class FRogueBlessingChoicesTest;
    friend class FRoguePowerScrollChoicesTest;
    friend class FRogueLunarVolleyChoicesTest;
    friend class FRoguePowerCadenceChoicesTest;
    friend class FRogueUncappedCadenceTest;
    friend class FRoguePowerCadenceFrameRateTest;
    float PresentationTimer = 0.f;
    void SynchronizeRimeWard();
    void TickPresentation(float DeltaSeconds);
    float GuardRemaining = 0.f;
    float SlipstreamRemaining = 0.f;
    float WarCryRemaining = 0.f;
    float OutOfDanger = 0.f;
    float EconomyTimer = 0.f;
    float EvolutionGuardRemaining=0.f, BorrowedMomentRemaining=0.f;
    TMap<FName,int32> EvolutionCastCounts;
    struct FEvolutionMark { float Remaining=0.f, DamageBonus=0.f; };
    TMap<TWeakObjectPtr<ARogueEnemy>,TMap<FName,FEvolutionMark>> EvolutionTargetMarks;
    void TickEvolutionMarks(float DeltaSeconds);
    struct FEvolutionEvent
    {
        FName PowerId;
        FVector Origin=FVector::ZeroVector;
        TWeakObjectPtr<ARogueEnemy> Target;
        float Remaining=0.f,Radius=0.f,Damage=0.f,Slow=0.f,Bleed=0.f,Heal=0.f,HealingRange=0.f;
        bool bStrike=false,bHex=false,bSecondary=true,bIsEcho=false;
        bool bCapturedTargets=false;
        TMap<TWeakObjectPtr<ARogueEnemy>,float> CapturedDamage;
    };
    TArray<FEvolutionEvent> EvolutionEvents;
    bool bEvolutionSecondary=false,bEvolutionEcho=false;
    void TickEvolutionEvents(float DeltaSeconds);
    void QueueEvolutionPulse(FName Id,FVector Origin,float Delay,float Radius,float Damage,float Slow=0.f,float Bleed=0.f,bool bHex=false,bool bIsEcho=false);
    void QueueEvolutionStrike(FName Id,ARogueEnemy* Target,float Delay,float Damage,bool bIsEcho=false);
    void QueueEvolutionHeal(FName Id,FVector Origin,float Delay,float Amount,float Range=0.f);
    void OnEvolutionPulse(FName Id,FVector Origin,float Radius,float Damage,float Slow,float Bleed,bool bHex,int32 Targets,int32 BleedingTargets);
    void CaptureEvolutionEchoes(int32 First,const TMap<TWeakObjectPtr<ARogueEnemy>,float>& Hits,float RootDamage);
    struct FPowerEchoTarget
    {
        TWeakObjectPtr<ARogueEnemy> Target;
        FRogueDamageHit Hit;
    };
    struct FPowerEchoEvent
    {
        FName PowerId;
        float Remaining=.2f;
        TArray<FPowerEchoTarget> Hits;
    };
    TArray<FPowerEchoEvent> PowerEchoEvents;
    void TickPowerEchoes(float DeltaSeconds);
    bool HasReservedPowerEcho(FName PowerId) const;
    void OnGroundEvolutionKilled(const FVector& Location);
    void ApplyWeaponUpgrades(FRogueStats& Stats) const;
    void ConfigureWeaponUpgradeProjectile(FRogueProjectileOptions& Options) const;
    void OnWeaponUpgradeHit(ARogueEnemy* Enemy,bool bCritical);
    bool IsUpgradeEligible(FName Id) const;
    FString DescribeMasteryAt(FName Id,int32 Rank,ERogueRarity Rarity) const;
    void TickMasteryPowers(float DeltaSeconds);
    struct FGroundPower
    {
        FName Id;
        FName VisualKey;
        FVector Origin=FVector::ZeroVector;
        FVector Direction=FVector::ForwardVector;
        FVector ReleaseOrigin=FVector::ZeroVector;
        float GrowthDuration=1.f,TravelDuration=0.f,Width=0.f;
        int32 ClusterCount=1,NextCluster=0;
        uint32 CastSerial=0;
        float Age=0.f, Duration=3.f, Radius=150.f, Damage=0.f, NextTick=0.f, NextVisual=0.f;
        bool bSecondary=false,bReturning=false,bIsEcho=false;
        TSet<TWeakObjectPtr<ARogueEnemy>> Hit;
        // Source-side damage and Echo scaling are captured per original target;
        // target resistance and vulnerability still resolve when the Echo lands.
        TMap<TWeakObjectPtr<ARogueEnemy>,float> CapturedEchoDamage;
    };
    TArray<FGroundPower> GroundPowers;
    struct FBankedFireStrike
    {
        FName VisualKey;
        FVector Origin=FVector::ZeroVector,Position=FVector::ZeroVector,TargetPosition=FVector::ZeroVector;
        TWeakObjectPtr<ARogueEnemy> Target;
        float Age=0.f,Duration=.25f,Damage=0.f,BurningDPS=0.f,BurnDuration=3.f,Radius=24.f;
        bool bFlashover=false;
    };
    TArray<FBankedFireStrike> BankedFireStrikes;
    float SearingReadyHeat=0.f;
    void TickBankedFire(float Dt);
    // Committed world-space deliveries. Damage never depends on the VFX pool.
    struct FMotionPower
    {
        FName Id,VisualKey;
        FVector Origin=FVector::ZeroVector,Position=FVector::ZeroVector,End=FVector::ZeroVector;
        float Age=0.f,Duration=1.f,Radius=100.f,Damage=0.f,Slow=0.f,Bleed=0.f;
        float NextPulse=0.f,Speed=400.f;
        int32 Step=0;
        bool bReleased=false,bWasMoving=false,bAllowEcho=true;
        TWeakObjectPtr<ARogueEnemy> Target;
        TSet<TWeakObjectPtr<ARogueEnemy>> Hits;
        TWeakObjectPtr<ARogueEnemy> SourceTarget,NextTarget;
        TMap<TWeakObjectPtr<ARogueEnemy>,float> CapturedDamage;
        int32 BleedingTargets=0;
    };
    TArray<FMotionPower> MotionPowers;
    uint32 MotionSequence=0;
    void BeginMotionPower(FName Id,FVector Origin,FVector End,float Radius,float Damage,float Slow=0.f,float Bleed=0.f);
    void TickMotionPowers(float Dt);
    void FinishMotionPower(FMotionPower& Cast);
    struct FPulseDelivery
    {
        TSet<TWeakObjectPtr<ARogueEnemy>>* Hits=nullptr;
        TMap<TWeakObjectPtr<ARogueEnemy>,float>* CapturedDamage=nullptr;
        int32* BleedingTargets=nullptr;
        bool bFinish=true,bVisual=true,bSharedBudget=false;
        FVector PathStart=FVector::ZeroVector,PathEnd=FVector::ZeroVector;
        bool bSwept=false;
    };
    struct FCinderPatch { FName VisualKey; FVector Origin=FVector::ZeroVector; float Age=0.f,Duration=0.f,Radius=0.f,VisualDistance=0.f; };
    TArray<FCinderPatch> CinderPatches;
    TMap<TWeakObjectPtr<ARogueEnemy>,float> CinderExposure;
    FVector CinderLastPosition=FVector::ZeroVector;
    float CinderDistanceRemaining=0.f,CinderTickRemaining=0.f;
    bool bCinderTracking=false;
    uint32 GroundVisualSequence=0;
    void TickCinderTrail(float DeltaSeconds);
    int32 Souls = 0;
    int32 SoulKills = 0;
    bool bDispatching = false;
    bool Ready(FName Id, float Period, float DeltaSeconds);
    float DamageScale() const;
    void Pulse(FVector Center,float Radius,float Damage,FName PowerId,float Slow=0.f,float Bleed=0.f,bool bHex=false,bool bAllowEcho=true,FPulseDelivery* Delivery=nullptr);
    void Strike(ARogueEnemy* Enemy,float Damage,FName PowerId,bool bAllowEcho=true);
    void MaintainArmies();
    struct FTargetVine
    {
        TWeakObjectPtr<AActor> Source;
        TWeakObjectPtr<ARogueEnemy> Target;
        FVector Start=FVector::ZeroVector,End=FVector::ZeroVector,TargetPosition=FVector::ZeroVector;
        FName VisualKey;
        float StartTime=0.f,GrowthDuration=.25f,Duration=.55f,Progress=0.f;
        bool bBranch=false,bArrived=false,bFinished=false;
    };
    struct FVineCast
    {
        int32 Serial=0;
        float Elapsed=0.f,Reach=360.f,Radius=24.f,Damage=0.f,Slow=.3f;
        TArray<FTargetVine> Vines;
        TSet<TWeakObjectPtr<ARogueEnemy>> Reserved;
        TSet<TWeakObjectPtr<ARogueEnemy>> Hit;
    };
    struct FOrbitStone { FVector Position=FVector::ZeroVector; TSet<TWeakObjectPtr<ARogueEnemy>> Contacts; int32 EvolutionHitCount=0; };
    TArray<FVineCast> VineCasts;
    TArray<FOrbitStone> OrbitStones;
    TMap<TWeakObjectPtr<ARogueEnemy>,FVector> StonePreviousTargets;
    float StoneOrbitAngle=0.f,BirdAccumulator=0.f;
    FVector StonePreviousCenter=FVector::ZeroVector;
    int32 BirdPulseCount=0,ThornCastCount=0,StoneImpactCount=0;
    void TickPan(float DeltaSeconds);
    void ResetPan();
    float PanDamageMultiplier() const;
    FString DescribeAt(int32 Index,int32 Rank,ERogueRarity Rarity) const;
    friend class FRogueGroundEvolutionTest;
    friend class FRogueClassicEvolutionTest;
    friend class FRogueUndertowTest;
    friend class FRoguePowerEchoTest;
    friend class FRogueMasteryMotionTest;
    friend class FRogueRoadPresentationTest;
    friend class FRoguePowerMotionTest;
    friend class URoguePowerMotionAudit;
};
