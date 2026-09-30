#pragma once

#include "CoreMinimal.h"
#include "RogueDamage.h"
#include "RogueCombatTypes.generated.h"

class ARogueEnemy;
/** Shared by all members of one weapon volley, including delayed melee echoes. */
struct FRogueWeaponVolleyBudget
{
    int32 VolleyNumber = 0;
    uint32 NamedItemTriggeredMask = 0;
    int32 RemainingChains = 0;
    TSet<TWeakObjectPtr<ARogueEnemy>> ProcTargets;
};

/** One finite projectile lineage. Split children cannot recursively split or proc. */
USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueProjectileOptions
{
    GENERATED_BODY()
    TSharedPtr<FRogueWeaponVolleyBudget> WeaponVolley;
    bool bSecondaryWeaponHit = false;
    bool bIsEcho = false;
    bool bEchoWillFollow = false;
    bool bAllowPowerEcho = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ChainCount = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ChainRange = 360.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ChainRetention = .75f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 SplitCount = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SplitDamageMultiplier = .4f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float DamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SpeedMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BleedDamagePerSecond = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SlowFraction = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SlowDuration = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bPrimary = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bAllowProcs = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bSummon = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bOverrideDamageType = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueDamageType DamageType = ERogueDamageType::Physical;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRogueStatusPayload StatusPayload;
};

UENUM(BlueprintType)
enum class ERogueSummonKind : uint8 { SkeletonWarrior, SkeletonArcher, Ghost, GraveCaptain, AlphaWolf };

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueSummonRequest
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueSummonKind Kind = ERogueSummonKind::SkeletonWarrior;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName SourceId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Damage = 12.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxHealth = 45.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Duration = 24.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackInterval = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MoveSpeed = 390.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackRange = 85.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bMagical = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bOverrideDamageType = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueDamageType DamageType = ERogueDamageType::Physical;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRogueStatusPayload StatusPayload;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueSummonSnapshot
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 ActiveCount = 0;
    UPROPERTY(BlueprintReadOnly) int32 Capacity = 8;
    UPROPERTY(BlueprintReadOnly) int32 Warriors = 0;
    UPROPERTY(BlueprintReadOnly) int32 Archers = 0;
    UPROPERTY(BlueprintReadOnly) int32 Ghosts = 0;
    UPROPERTY(BlueprintReadOnly) int32 Captains = 0;
    UPROPERTY(BlueprintReadOnly) int32 Wolves = 0;
    UPROPERTY(BlueprintReadOnly) int32 AlphaLeaders = 0;
    UPROPERTY(BlueprintReadOnly) int32 PoolCount = 0;
};
