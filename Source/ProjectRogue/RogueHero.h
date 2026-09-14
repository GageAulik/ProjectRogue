#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "RogueTypes.h"
#include "RogueCombatTypes.h"
#include "RogueHero.generated.h"

class UCameraComponent;
class URogueSpriteComponent;
class ARogueGameMode;
class ARogueEnemy;

struct FRogueWeaponProfile
{
    float DamageMultiplier = 1.f;
    float IntervalMultiplier = 1.f;
    float ProjectileSpeed = 960.f;
    float BonusCriticalChance = 0.f;
    float SplashRadius = 0.f;
    float FanDegrees = 8.f;
};

/** Melee geometry and cadence. Every valid target is hit once at full strike damage. */
struct FRogueMeleeProfile
{
    float Reach = 180.f;
    float Radius = 36.f;
    int32 TotalStrikes = 1;
    float FollowupInterval = .72f; // Compatibility name: the interval between independent attacks.
    float HalfAngleDegrees = 0.f; // Zero is a spear capsule; Sword uses a swept sector.
};

UCLASS()
class PROJECTROGUE_API ARogueHero : public APawn
{
    GENERATED_BODY()
public:
    ARogueHero();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(BlueprintReadOnly) float Health = 100.f;
    UPROPERTY(BlueprintReadOnly) float Stamina = 100.f;
    UPROPERTY(BlueprintReadOnly) FRogueStats Stats;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
    UPROPERTY(EditAnywhere, Category="Combat") float TargetRange = 1200.f;
    UPROPERTY(EditAnywhere, Category="Combat") float DodgeSpeed = 1250.f;
    UPROPERTY(EditAnywhere, Category="Combat") float DodgeDuration = 0.2f;
    UPROPERTY(EditAnywhere, Category="Combat") float BaseDodgeRecharge = 5.f;
    void SetMoveInput(FVector2D Input);
    void SetManualAim(bool bEnabled, const FVector& WorldPoint);
    bool IsManualAimEnabled() const { return bManualAim; }
    FVector GetAimDirection() const;
    bool IsPrimaryAttackPending() const { return bAttackPending; }
    float GetPrimaryAttackWindupRemaining() const { return AttackWindupRemaining; }
    static constexpr float MovementPacingMultiplier = .90f;
    static float CalculateDodgeRechargeDuration(const FRogueStats& InStats, float BaseSeconds = 5.f);
    int32 GetDodgeCharges() const { return DodgeCharges; }
    int32 GetMaxDodgeCharges() const { return 2; }
    float GetDodgeRechargeDuration() const;
    float GetDodgeRechargeRemaining() const;
    float GetDodgeRechargeProgress() const { return DodgeCharges >= GetMaxDodgeCharges() ? 1.f : DodgeRechargeProgress; }
    float GetEffectiveMoveSpeed() const;
    static float ScaleCombatHealing(float Amount) { return FMath::Max(0.f, Amount) * FRogueStats::CombatHealingFactor; }
    void Heal(float Amount);
    UFUNCTION(BlueprintCallable) void TryDodge();
    void ResetForRun();
    void RefreshStats();
    void ReceiveDamage(float Amount, FName SourceId = NAME_None);
    void ApplySlow(float Fraction, float Duration);
    void ReceiveKill(ARogueEnemy* Enemy = nullptr);
    bool HasKeystone(FName Id) const;
    FRogueStats GetCombatStats() const;
    ERogueWeapon GetActiveWeapon() const;
    static FRogueWeaponProfile GetWeaponProfile(ERogueWeapon Weapon);
    static FRogueStats ApplyWeaponProfile(FRogueStats BaseStats, ERogueWeapon Weapon);
    static float GetPrimaryRangeMultiplier(const FRogueStats& AttackStats);
    static float GetPrimaryProjectileRange(const FRogueStats& AttackStats);
    static constexpr float MaximumMeleeReach = 1200.f;
    bool IsMeleeWeapon() const { return GetActiveWeapon() == ERogueWeapon::Spear || GetActiveWeapon() == ERogueWeapon::Sword; }
    static FRogueMeleeProfile GetMeleeProfile(const FRogueStats& AttackStats, float SpeedMultiplier = 1.f, ERogueWeapon Weapon = ERogueWeapon::Spear);
    FRogueMeleeProfile GetCurrentMeleeProfile() const;
    FString GetPrimaryAttackDescription() const;
    int32 GetPendingMeleeFollowups() const { return MeleeFollowupsRemaining; }
    int32 GetReleasedMeleeStrikeCount() const { return ReleasedMeleeStrikes; }
    int32 GetLastMeleeHitCount() const { return LastMeleeHitCount; }
    static bool MeleeHitsTarget(const FVector& Start, const FVector& Direction, float Reach, float Radius,
        const FVector& Target, float TargetRadius);
    static bool SwordHitsTarget(const FVector& Start, const FVector& Direction, float Reach, float HalfAngleDegrees,
        const FVector& Target, float TargetRadius);
    static bool HasClearMeleePath(const UObject* Context, const FVector& Start, const FVector& End, float Radius = 3.f);
    static float GetClearMeleeReach(const UObject* Context, const FVector& Start, const FVector& Direction,
        float Reach, float Radius);
    bool IsPointInCombatView(const FVector& Point, float Margin = 20.f) const;
    ARogueEnemy* FindVisibleEnemy(const TArray<ARogueEnemy*>& Excluded = {}) const;
    bool IsDodging() const { return DodgeRemaining > 0.f; }
    bool IsInvulnerable() const { return InvulnerabilityRemaining > 0.f; }
    bool IsMagicalPrimary() const { return bMagicalPrimary; }
    FName GetWeaponEffect() const;
    static float EffectsStrength(const UObject* WorldContext);
    void AddCameraImpulse(float Strength);
private:
    friend class FRogueCombatTextHealingTest;
    friend class FRogueRunDamageAttributionTest;
    friend class FRogueEncounterCombatTest;
    friend class FRogueWeaponsAndEnemiesTest;
    friend class FRogueAnimationTest;
    friend class FRogueCasterAndRelicsTest;
    friend class FRogueChainsAndSummonsTest;
    friend class FRogueMeleeCombatTest;
    friend class FRogueCombatPacingTest;
    UPROPERTY() TObjectPtr<ARogueGameMode> Mode;
    FVector2D MoveInput = FVector2D::ZeroVector;
    bool bManualAim = false;
    FVector ManualAimDirection = FVector::ForwardVector;
    FVector LastDirection = FVector(0.f, -1.f, 0.f);
    FVector DodgeDirection = FVector::ZeroVector;
    float AttackCountdown = 0.2f;
    float AttackWindupRemaining = 0.f;
    bool bAttackPending = false;
    FVector AttackDirection = FVector::ForwardVector;
    TWeakObjectPtr<ARogueEnemy> AttackTarget;
    FRogueMeleeProfile MeleeProfile;
    FRogueStats MeleeAttackStats;
    FRogueProjectileOptions MeleeOptions;
    FName MeleeEffectId;
    int32 MeleeFollowupsRemaining = 0;
    int32 ReleasedMeleeStrikes = 0;
    int32 LastMeleeHitCount = 0;
    float MeleeFollowupCountdown = 0.f;
    int32 VolleyCount = 0;
    bool bMagicalPrimary = false;
    bool bBlinkDodge = false;
    bool bSwiftStep = false;
    bool bWolfLunge = false;
    FName SignatureAbility;
    float VisualTrailCountdown = 0.f;
    float CameraImpulse = 0.f;
    float CameraImpulseTime = 0.f;
    float DodgeRemaining = 0.f;
    int32 DodgeCharges = 2;
    float DodgeRechargeProgress = 0.f;
    float InvulnerabilityRemaining = 0.f;
    float HitFlashRemaining = 0.f;
    float SlowRemaining = 0.f;
    float SlowFraction = 0.f;
    float StationaryTime = 0.f;
    float DodgeBuffRemaining = 0.f;
    float AbsorbRemaining = 0.f;
    bool bCounterReady = false;
    bool bFleetReady = false;
    bool bWolfReprisalReady = false;
    float GravehideRemaining = 0.f;
    float GravehideCooldown = 0.f;
    void FireWeapon();
    void BeginWeaponAttack();
    ARogueEnemy* FindMeleeEnemy(const FRogueMeleeProfile& Profile, bool bRespectAim) const;
    void ReleaseMeleeStrike(bool bFollowup);
    void CancelMeleeCombo();
    void UpdateDodgeDisplay();
    void TickDodgeRecharge(float DeltaSeconds);
    void PulseDamage(const FVector& Center, float Radius, float Damage, bool bPhysical, float Slow, float SlowDuration, float Bleed = 0.f, FName SourceId = NAME_None);
};
