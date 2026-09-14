#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueTypes.h"
#include "RogueCombatTypes.h"
#include "RogueProjectile.generated.h"

class URogueSpriteComponent;
class URogueArtSpriteComponent;
class ARogueEnemy;
class ARogueGameMode;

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
    float GetMaximumTravelDistance() const { return MaximumTravelDistance; }
    float GetHitRadius() const { return Radius; }
    float GetSplashRadius() const { return SplashRadius; }
    void SetAppearance(FName Name, float Width, float Height, bool bGround = false);
    int32 GetCompletedChainCount() const { return ChainIndex; }
    bool IsPrimaryProjectile() const { return Options.bPrimary && !bHostile; }
    bool IsHostileProjectile() const { return bHostile; }
    void SetDamageSource(FName InSource);
    FName GetDamageSource() const { return DamageSourceId; }
    void SetSecondaryBleedSource(FName InSource, float DamagePerSecond)
    { SecondaryBleedSourceId = InSource; SecondaryBleedDamage = FMath::Clamp(DamagePerSecond, 0.f, BleedDamage); }
    void ConfigureOptions(const FRogueProjectileOptions& InOptions);
    void SetSpellVisual(FName PowerId, bool bReplacePhysicalSprite = true);
    int32 GetSpellFrameIndex() const { return SpellFrame; }
    FName GetSpellVisualId() const { return SpellPowerId; }
    bool HasWardenSoulVisual() const { return bWardenSoulVisual; }
    FVector GetWardenVisualCoreLocation() const;
    static ARogueProjectile* SpawnBounded(UWorld* World, FVector Position);
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> SpellSprite;
    // The same swept test is exercised by combat automation and actual projectiles.
    static bool SegmentHitsCircle(const FVector& Start, const FVector& End, const FVector& Center,
        float Radius, float& OutFraction);
private:
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    friend class FRogueRunDamageAttributionTest;
    friend class FRogueWeaponsAndEnemiesTest;
    friend class FRogueCasterAndRelicsTest;
    friend class FRogueChainsAndSummonsTest;
    friend class FRogueWardenProjectileArtTest;
    friend class URogueLightingValidationSubsystem;
    FVector Velocity = FVector::ZeroVector;
    float Damage = 18.f;
    float BleedDamage = 0.f;
    FName DamageSourceId;
    FName SecondaryBleedSourceId;
    float SecondaryBleedDamage = 0.f;
    float RemainingLife = 2.5f;
    float Radius = 14.f;
    int32 PierceRemaining = 0;
    float SplashRadius = 0.f;
    float DistanceTraveled = 0.f;
    float MaximumTravelDistance = 2000.f;
    bool bHostile = false;
    bool bMagicalDamage = false;
    FName SpecialEffectId;
    float SplashDamageMultiplier = .55f;
    float TrailCountdown = 0.f;
    FName SpellPowerId;
    float SpellAge = 0.f;
    int32 SpellFrame = -1;
    bool bReplacePhysicalSprite = false;
    bool bWardenSoulVisual = false;
    void UpdateWardenSoulVisual(float DeltaSeconds);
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
    void ApplySplash(const FVector& Impact, ARogueEnemy* DirectTarget);
};
