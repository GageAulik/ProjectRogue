#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RogueTypes.h"
#include "RogueDivinity.generated.h"

class ARogueGameMode;
class ARogueEnemy;
class ARogueSpiritFlock;
class ARogueRimeWardVisual;
struct FRogueProjectileOptions;

struct FRoguePanStoneSnapshot
{
    FVector Position=FVector::ZeroVector;
    bool bReady=false;
    float RechargeRemaining=0.f;
};
struct FRoguePanSnapshot
{
    float BirdRadius=0.f;
    float BirdTickRemaining=0.f;
    float StoneOrbitRadius=0.f;
    int32 BirdPulseCount=0;
    int32 ThornCastCount=0;
    int32 StoneImpactCount=0;
    int32 ActiveVineCasts=0;
    TArray<FRoguePanStoneSnapshot> Stones;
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
    float GetStoneWardRegenerationSeconds() const;
    int32 GetStoneWardCount() const;
    int32 GetThornlashRayCount() const;
    float GetThornlashReach() const;
    FRoguePanSnapshot GetPanSnapshot() const;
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
    static float QualityMultiplier(ERogueRarity Rarity);
    static int32 SilverVolleyAttacksPerRank(ERogueRarity Rarity);
    int32 GetSilverVolleyAttackBonus() const;
    int32 PreviewSilverVolleyAttackBonus(int32 NextRank, ERogueRarity NextQuality) const;
    // Call before rank/quality mutation, including quality-only promotions.
    void RecordSilverVolleyAcquisition(int32 OldRank, ERogueRarity OldQuality, int32 NextRank, ERogueRarity NextQuality);
    int32 GetRank(FName Id) const;
    ERogueRarity GetRarity(FName Id) const;
    float GetValue(FName Id) const;
    FString DescribePower(int32 Index) const;
    FString DescribeChoice(int32 ChoiceSlot) const;
    FString DescribeEffect(int32 Index) const;
    bool IsEligible(int32 Index) const;
    void GenerateChoices();
    bool AcquireChoice(int32 ChoiceSlot);
    // Explicit descent reset. Ordinary effect resets and level-up generation never refill charges.
    void StartRunChoices();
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
private:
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
    };
    TArray<FLockedBlessingOffer> LockedOffers;
    TSet<FName> BanishedPowers;
    TMap<FName,int32> ChoiceCharges;
    int32 ChoiceGeneration = 0;
    void GenerateChoiceSet(const TSet<int32>& PreservedPowers, bool bPreferDifferent);
    FString GetChoiceActionReason(int32 Slot, FName ChargeId) const;
    friend class FRogueBlessingChoicesTest;
    float PresentationTimer = 0.f;
    void SynchronizeRimeWard();
    void TickPresentation(float DeltaSeconds);
    float GuardRemaining = 0.f;
    float SlipstreamRemaining = 0.f;
    float WarCryRemaining = 0.f;
    float OutOfDanger = 0.f;
    float EconomyTimer = 0.f;
    int32 Souls = 0;
    int32 SoulKills = 0;
    bool bDispatching = false;
    bool Ready(FName Id, float Period, float DeltaSeconds);
    float DamageScale() const;
    void Pulse(FVector Center,float Radius,float Damage,FName PowerId,float Slow=0.f,float Bleed=0.f,bool bHex=false);
    void Strike(ARogueEnemy* Enemy,float Damage,FName PowerId);
    void MaintainArmies();
    struct FVineCast
    {
        FVector Origin=FVector::ZeroVector;
        FVector Direction=FVector::ForwardVector;
        float Elapsed=0.f,Reach=360.f,Radius=24.f,Damage=0.f,Slow=.3f;
        int32 RayCount=3;
        TSet<TWeakObjectPtr<ARogueEnemy>> Hit;
    };
    struct FOrbitStone { FVector Position=FVector::ZeroVector; float RechargeRemaining=0.f,RechargeDuration=5.f; };
    TArray<FVineCast> VineCasts;
    TArray<FOrbitStone> OrbitStones;
    float PanTime=0.f,BirdAccumulator=0.f;
    int32 BirdPulseCount=0,ThornCastCount=0,StoneImpactCount=0;
    void TickPan(float DeltaSeconds);
    void ResetPan();
    float PanDamageMultiplier() const;
    FString DescribeAt(int32 Index,int32 Rank,ERogueRarity Rarity) const;
};
