#pragma once

#include "CoreMinimal.h"
#include "RogueDamage.generated.h"

struct FRogueWeaponVolleyBudget;

/** A hit has exactly one damage type. Delivery tags and statuses are independent. */
UENUM(BlueprintType)
enum class ERogueDamageType : uint8 { Physical, Magic, Fire, Lightning, Ice, Earth };

enum class ERogueDamageDelivery : uint8
{
    None=0, Melee=1, Projectile=2, Area=4, Summon=8, Weapon=16, DamageOverTime=32
};
ENUM_CLASS_FLAGS(ERogueDamageDelivery);

UENUM(BlueprintType)
enum class ERogueStatusEffect : uint8 { None, Burning, Electrified, Frost, Decay };

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueDamageTypeValues
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Physical=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Magic=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Fire=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Lightning=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Ice=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Earth=0.f;
    float Get(ERogueDamageType Type) const;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueStatusPayload
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueStatusEffect Effect=ERogueStatusEffect::None;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Magnitude=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float DPS=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Duration=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Chance=1.f;
};

struct PROJECTROGUE_API FRogueDamageHit
{
    float Amount=0.f;
    ERogueDamageType Type=ERogueDamageType::Physical;
    ERogueDamageDelivery Delivery=ERogueDamageDelivery::None;
    FName SourceId;
    bool bFromSummon=false;
    bool bCritical=false;
    // One shared recursion/proc marker for weapon, Power, equipment and summon
    // repeats. Echo packets retain source/type attribution but carry damage only.
    bool bIsEcho=false;
    // Set on an originating hit when its action has already reserved the one
    // Echo it is allowed to create. Other Echo sources must then deduplicate.
    bool bEchoWillFollow=false;
    // Root Power damage may reserve a shared delayed Echo. Secondary passes,
    // chains, splits and other descendants clear this without pretending to be
    // Echoes themselves.
    bool bAllowEcho=true;
    // DOT packets never reapply statuses, crit, execute, or trigger other attacks.
    bool bAllowStatus=true;
    bool bTypeBonusApplied=false;
    // Main weapon contacts retain their original volley identity across flight.
    // Splash, subordinate echoes and item-created hits cannot trigger named gear.
    bool bAllowEquipmentProcs=true;
    int32 WeaponVolley=0;
    TSharedPtr<FRogueWeaponVolleyBudget> EquipmentVolley;
    float BleedDPS=0.f;
    FName SecondaryBleedSource;
    float SecondaryBleedDPS=0.f;
    FRogueStatusPayload Status;
};

namespace RogueDamage
{
    PROJECTROGUE_API ERogueDamageType TypeForSource(FName SourceId,bool bLegacyPhysical=false);
    PROJECTROGUE_API ERogueDamageType TypeForSource(FName SourceId,ERogueDamageType Fallback);
    PROJECTROGUE_API ERogueDamageDelivery DeliveryForSource(FName SourceId);
    PROJECTROGUE_API FRogueDamageHit LegacyHit(float Amount,bool bPhysical,FName SourceId,bool bSummon=false);
    PROJECTROGUE_API FString TypeName(ERogueDamageType Type);
    PROJECTROGUE_API float ResolveAmount(float Amount,float TypeBonus,float Resistance,float Vulnerability=0.f);
}
