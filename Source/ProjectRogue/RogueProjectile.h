#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueTypes.h"
#include "RogueCombatTypes.h"
#include "RogueDamage.h"
#include "RogueProjectile.generated.h"

class URogueSpriteComponent;
class URogueArtSpriteComponent;
class ARogueEnemy;
class ARogueSummon;
class ARogueGameMode;
class ARogueHero;
struct FRogueMoonScytheProfile;

UCLASS()
class PROJECTROGUE_API ARogueCombatEffect : public AActor
{
    GENERATED_BODY()
public:
    ARogueCombatEffect();
    virtual void Tick(float DeltaSeconds) override;
    void Initialize(FLinearColor Color, float Diameter, float Duration, bool bExpand = true, bool bGround = true);
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
private:
    float Remaining = 0.3f;
    float Lifetime = 0.3f;
    float Size = 150.f;
    bool bExpanding = true;
};

UCLASS()
class PROJECTROGUE_API ARogueProjectile : public AActor
{
    GENERATED_BODY()
public:
    ARogueProjectile();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void Initialize(const FVector& Direction, float InDamage, int32 InPierce, bool bInHostile = false,
        float InSpeed = 900.f, float InBleedDamage = 0.f, bool bCritical = false);
    void InitializeWeapon(const FVector& Direction, float InDamage, int32 InPierce, ERogueWeapon Weapon,
        float AreaMultiplier, float TravelRange, float InBleedDamage = 0.f, bool bCritical = false,
        bool bMagical = false, FName EffectId = NAME_None, float PrimaryRangeMultiplier = 1.f);
    void InitializeMoonScythe(const FVector& Direction,const FRogueMoonScytheProfile& Profile,int32 VolleyIndex=0,int32 VolleyCount=1);
    static void AssignMoonVolleyTargets(TArrayView<ARogueProjectile*> Volley,const FVector& Aim);
    float GetMaximumTravelDistance() const { return MaximumTravelDistance; }
    float GetHitRadius() const { return Radius; }
    float GetSplashRadius() const { return SplashRadius; }
    void SetAppearance(FName Name, float Width, float Height, bool bGround = false);
    int32 GetCompletedChainCount() const { return ChainIndex; }
    bool IsPrimaryProjectile() const { return Options.bPrimary && !bHostile; }
    bool IsHostileProjectile() const { return bHostile; }
    void SetDamageSource(FName InSource);
    FName GetDamageSource() const { return DamageSourceId; }
    void SetDamageType(ERogueDamageType Type) { DamageType=Type; bMagicalDamage=Type!=ERogueDamageType::Physical; }
    ERogueDamageType GetDamageType() const { return DamageType; }
    void SetStatusPayload(const FRogueStatusPayload& Payload) { StatusPayload=Payload; }
    void SetSecondaryBleedSource(FName InSource, float DamagePerSecond)
    { SecondaryBleedSourceId = InSource; SecondaryBleedDamage = FMath::Clamp(DamagePerSecond, 0.f, BleedDamage); }
    void ConfigureOptions(const FRogueProjectileOptions& InOptions);
    void SetPowerLinger(float Seconds){PowerLinger=FMath::Max(0.f,Seconds);}
    void SetSpellVisual(FName PowerId, bool bReplacePhysicalSprite = true);
    int32 GetSpellFrameIndex() const { return SpellFrame; }
    FName GetSpellVisualId() const { return SpellPowerId; }
    bool IsMoonReturning() const { return bMoonScythe && bMoonReturning; }
    int32 GetMoonAscensionBranch() const { return MoonAscensionBranch; }
    int32 GetMoonAscensionPhase() const { return MoonAscensionPhase; }
    virtual void ApplyWorldOffset(const FVector& Offset,bool bWorldShift) override;
    bool HasWardenSoulVisual() const { return bWardenSoulVisual; }
    FVector GetWardenVisualCoreLocation() const;
    void SetCasterProjectileVisual();
    bool HasCasterProjectileVisual() const { return bCasterProjectileVisual; }
    FVector GetCasterVisualCoreLocation() const;
    static ARogueProjectile* SpawnBounded(UWorld* World, FVector Position);
    // Learned Lunar Volley counts are independent of the ordinary shot budget.
    static ARogueProjectile* SpawnMoonScythe(UWorld* World, FVector Position);
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> SpellSprite;
    // The same swept test is exercised by combat automation and actual projectiles.
    static bool SegmentHitsCircle(const FVector& Start, const FVector& End, const FVector& Center,
        float Radius, float& OutFraction);
private:
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    friend class FRogueWeaponBalanceTest;
    friend class FRogueDodgeProjectileTest;
    friend class FRogueRunDamageAttributionTest;
    friend class FRogueWeaponsAndEnemiesTest;
    friend class FRogueCasterAndRelicsTest;
    friend class FRogueChainsAndSummonsTest;
    friend class FRogueWardenProjectileArtTest;
    friend class FRogueCasterProjectileArtTest;
    friend class URogueCasterProjectileVisualAudit;
    friend class FRogueBossProjectilePierceTest;
    friend class FRogueProjectilePersistenceTest;
    friend class FRogueSpearProjectileCleanupTest;
    friend class FRogueMoonScytheProjectileTest;
    friend class FRogueLunarVolleyProjectileTest;
    friend class FRogueAscensionCompanionTest;
    friend class FRogueOverdriveCompanionTest;
    friend class URogueLightingValidationSubsystem;
    FVector Velocity = FVector::ZeroVector;
    float Damage = 18.f;
    float BleedDamage = 0.f;
    FName DamageSourceId;
    FName SecondaryBleedSourceId;
    float SecondaryBleedDamage = 0.f;
    float RemainingLife = 2.5f;
    float Radius = 14.f;
    float PowerLinger=0.f;
    bool bPowerLingering=false,bPowerSpent=false;
    int32 PierceRemaining = 0;
    float SplashRadius = 0.f;
    float DistanceTraveled = 0.f;
    float MaximumTravelDistance = 2000.f;
    bool bHostile = false;
    bool bPierceSummons = false;
    bool bMagicalDamage = false;
    ERogueDamageType DamageType=ERogueDamageType::Physical;
    FRogueStatusPayload StatusPayload;
    FRogueDamageHit MakeDamageHit(float Multiplier=1.f,bool bArea=false,const ARogueEnemy* Target=nullptr) const;
    FName SpecialEffectId;
    float SplashDamageMultiplier = .55f;
    float TrailCountdown = 0.f;
    float PrimaryVisualCoverage = 1.f;
    FName SpellPowerId;
    float SpellAge = 0.f;
    int32 SpellFrame = -1;
    bool bReplacePhysicalSprite = false;
    bool bBasicWeaponVisual = false;
    void SetBasicWeaponVisual();
    void UpdateBasicWeaponVisual();
    bool bWardenSoulVisual = false;
    bool bCasterProjectileVisual = false;
    void UpdateCasterProjectileVisual(float DeltaSeconds);
    bool bMoonScythe = false;
    bool bMoonReturnEnabled = false, bMoonReturning = false, bMoonwake = false;
    TWeakObjectPtr<ARogueHero> MoonOwner;
    TWeakObjectPtr<ARogueEnemy> MoonTarget;
    TSharedPtr<TArray<TWeakObjectPtr<ARogueProjectile>>> MoonVolley;
    int32 MoonVolleyIndex=0,MoonVolleyCount=1,MoonOrbitPass=0;
    float MoonApproachLane=0.f,MoonSeekRemaining=0.f,MoonPhaseTempo=1.f;
    void AcquireMoonTarget();
    void UpdateMoonSeeking(float Dt);
    FVector MoonTargetPoint() const;
    float MoonOutboundSpeed = 420.f;
    int32 MoonAscensionBranch=0,MoonAscensionPhase=0;
    float MoonAscensionAge=0.f,MoonRootDamage=0.f,MoonAltitude=0.f,MoonOrbitAngle=0.f;
    FVector MoonAscensionOrigin=FVector::ZeroVector,MoonAscensionDestination=FVector::ZeroVector,MoonAscensionDirection=FVector::ForwardVector;
    bool TickMoonAscension(float DeltaSeconds);
    void BeginMoonOrbit();
    void HitMoonAscensionSegment(const FVector& Start,const FVector& End);
    void BeginMoonReturn();
    void UpdateMoonReturnVelocity();
    bool bMoonAnimationAtlas = false;
    float MoonAnimationRate = 16.f;
    void UpdateWardenSoulVisual(float DeltaSeconds);
    void UpdateMoonScytheVisual(float DeltaSeconds);
    void UpdateSpellVisual(float DeltaSeconds);
    void UpdatePhysicalFacing();
    FRogueProjectileOptions Options;
    int32 ChainsRemaining = 0;
    int32 ChainIndex = 0;
    bool bCriticalHit = false;
    bool bSplitTriggered = false;
    ERogueWeapon WeaponKind = ERogueWeapon::Spear;
    TWeakObjectPtr<ARogueEnemy> ChainTarget;
    TSharedPtr<TSet<TWeakObjectPtr<ARogueEnemy>>> LineageHits;
    bool TryChain(const FVector& Impact);
    void SplitAt(const FVector& Impact);
    bool HasHit(ARogueEnemy* Enemy) const;
    void ApplyWeaponDebuff(ARogueEnemy* Enemy);
    TArray<TWeakObjectPtr<ARogueEnemy>> HitEnemies;
    TArray<TWeakObjectPtr<ARogueEnemy>> SplashHitEnemies;
    TArray<TWeakObjectPtr<ARogueSummon>> DamagedSummons;
    void ApplySplash(const FVector& Impact, ARogueEnemy* DirectTarget);
};
