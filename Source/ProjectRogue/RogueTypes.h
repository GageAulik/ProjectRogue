#pragma once

#include "CoreMinimal.h"
#include "RogueDamage.h"
#include "RogueTypes.generated.h"

UENUM(BlueprintType)
enum class ERoguePhase : uint8 { Preparation, Playing, ChoosingBoon, Paused, Victory, Defeat, Interacting };

UENUM(BlueprintType)
enum class ERogueSlot : uint8 { Weapon = 0, Armor = 1, Boots = 2, Amulet = 3, Belt = 4, Gloves = 5, Ring = 6, Head = 7 };

UENUM(BlueprintType)
enum class ERogueRarity : uint8 { Common, Magic, Rare, Unique, Legendary };

UENUM(BlueprintType)
enum class ERogueInventorySort : uint8 { Newest, Rarity, Slot, Name, Level };

UENUM(BlueprintType)
enum class ERogueWeapon : uint8 { Spear = 0, Bow = 1, Staff = 2, Sword = 3 };

UENUM(BlueprintType)
enum class ERogueTalentEffect : uint8
{
    Stat, ExecuteDamage, KillHeal, DodgeHeal, DodgeCost, Experience, PickupRadius, HealthPickup, MagnetDrop,
    RuntimeKeystone, WeaponBleed, WeaponVsBleeding, WeaponVsControlled, DodgeAttackDamage, FinisherDamage,
    IndependentPowerDamage, MeleeEcho, WeaponSlow,
    // Append-only: talent-effect ordinals may appear in authored/save data.
    SummonEcho, EchoDamage,
    // Append-only: lets gear and talents grant the shared Echo rule to Powers.
    PowerEcho
};

UENUM(BlueprintType)
enum class ERogueTalentCondition : uint8 { Always, Spear, Bow, Staff, ArmorEquipped, BootsEquipped, AmuletEquipped, Sword };

UENUM(BlueprintType)
enum class ERogueAffix : uint8
{
    Strength, Stamina, MaxHealth, AttackSpeed, MoveSpeed, CritChance, CritDamage,
    ExtraProjectiles, Pierce, Area, Cooldown, ChainCount, ChainRange, ChainDamageRetention,
    SummonDamage, SummonAttackSpeed, SummonCapacity, SummonDuration, SummonHealth, PrimaryAttackRange,
    PhysicalDamage, MagicDamage, FireDamage, LightningDamage, IceDamage, EarthDamage
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueStats
{
    GENERATED_BODY()

    // Source values now state their actual small Life reward. No hidden scaling.
    static constexpr float CombatHealingFactor = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxHealth = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float HealthRegenerationPerSecond = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxStamina = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MoveSpeed = 420.f;
    // Derived runtime budget, rebuilt from the character baseline on every stat refresh.
    // These are not saved identities or authored stat values.
    float MovementBaseSpeed = 0.f;
    float MovementBonus = 0.f;
    float MovementTemporaryBonus = 0.f;
    float MovementPenalty = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Damage = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRogueDamageTypeValues DamageTypeBonuses;
    // Applied only when resolving basic attacks, not independently scaled divine spells.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BasicAttackDamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackInterval = .72f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float CritChance = .05f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float CritMultiplier = 1.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AreaMultiplier = 1.f;
    // Primary reach is an additive percentage pool, independent of area and chain search.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float PrimaryAttackRangeMultiplier = 1.f;
    // Named and conditional bonuses apply after the ordinary additive range pool.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BonusAttackRangeMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float CooldownMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ProjectileCount = 1;
    // Legacy presentation fields retained for old definitions and save-compatible
    // previews. Runtime converts any positive extra-attack count into one Echo.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MeleeEchoCount = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bBasicAttackEcho = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bPowerEcho = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bSummonAttackEcho = false;
    // Additive percentage expressed as a fraction: .08 changes 50% into 58%.
    // Intentionally uncapped so a committed Echo build can exceed 100%.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float EchoDamageBonus = 0.f;
    float GetEchoDamageMultiplier() const { return FMath::Max(0.f, .5f + EchoDamageBonus); }
    float WeaponBleedFraction = 0.f;
    float WeaponVsBleedingBonus = 0.f;
    float WeaponVsControlledBonus = 0.f;
    float DodgeAttackDamageBonus = 0.f;
    float FinisherDamageBonus = 0.f;
    float IndependentPowerDamageBonus = 0.f;
    float WeaponSlowFraction = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Pierce = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ExecuteDamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float KillHeal = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float DodgeHeal = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float DodgeCostMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ExperienceMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float PickupRadiusMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float HealthPickupMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MagnetDropMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ChainCount = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ChainRange = 360.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ChainDamageRetention = .75f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SummonDamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SummonAttackSpeedMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 SummonCapacityBonus = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SummonDurationMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SummonHealthMultiplier = 1.f;
    // Equipped wolf relics affect Alpha wolves without changing the Hades army.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 WolfLimitOverride = -1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float WolfDamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float WolfHealthMultiplier = 1.f;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueAffixRoll
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) ERogueAffix Type = ERogueAffix::Strength;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) float Value = 0.f;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueItem
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) FGuid Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) FString Name;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) ERogueSlot Slot = ERogueSlot::Weapon;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) ERogueRarity Rarity = ERogueRarity::Common;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) int32 ItemLevel = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) TArray<FRogueAffixRoll> Affixes;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) ERogueWeapon WeaponType = ERogueWeapon::Spear;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) FName BaseId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) FName NamedId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) FName SpecialEffectId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) bool bFavorite = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) bool bLocked = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) int32 RerollSlot = INDEX_NONE;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) int32 RerollCount = 0;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueRerollOption
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) ERogueAffix Type = ERogueAffix::Strength;
    UPROPERTY(BlueprintReadOnly) int32 Minimum = 0;
    UPROPERTY(BlueprintReadOnly) int32 Maximum = 0;
    UPROPERTY(BlueprintReadOnly) int32 Weight = 10;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRoguePendingReroll
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, BlueprintReadOnly) FGuid TransactionId;
    UPROPERTY(SaveGame, BlueprintReadOnly) FGuid ItemId;
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 AffixIndex = INDEX_NONE;
    UPROPERTY(SaveGame, BlueprintReadOnly) FRogueAffixRoll OldRoll;
    UPROPERTY(SaveGame, BlueprintReadOnly) FRogueAffixRoll NewRoll;
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 PaidCost = 0;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueNamedWeaponDefinition
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName Id;
    UPROPERTY(BlueprintReadOnly) FString Name;
    UPROPERTY(BlueprintReadOnly) FName BaseId;
    UPROPERTY(BlueprintReadOnly) ERogueRarity Rarity = ERogueRarity::Unique;
    UPROPERTY(BlueprintReadOnly) FName SpecialEffectId;
    UPROPERTY(BlueprintReadOnly) FString EffectDescription;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueBoonDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 SchoolIndex = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 IconIndex = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bLegendaryOnly = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Description;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Deity;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MaxRank = 3;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Prerequisite = -1;
    // Repeatable upgrades retain their existing ID and nominal MaxRank for
    // authored compatibility. Runtime progression ignores that gameplay cap.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bRepeatable = false;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueTalentModifier
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueTalentEffect Effect = ERogueTalentEffect::Stat;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueAffix Stat = ERogueAffix::Strength;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Value = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueTalentCondition Condition = ERogueTalentCondition::Always;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueTalentDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName CharacterId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Description;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Branch;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MaxRank = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Tier = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 RequiredPointsSpent = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 IconIndex = INDEX_NONE;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Cost = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Prerequisite = -1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueAffix Stat = ERogueAffix::Strength;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Value = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ERogueTalentEffect Effect = ERogueTalentEffect::Stat;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
    // Fixed graph-space center. Each incoming arrow is a mandatory max-rank source.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D GraphPosition = FVector2D::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> PrerequisiteIds;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName ExclusiveGroup;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bKeystone = false;
    // Empty uses the legacy Effect/Stat/Value above. Nonempty replaces that single effect.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FRogueTalentModifier> Modifiers;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueTalentPurchase
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, BlueprintReadOnly) FName TalentId;
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 Rank = 1;
    // Absent from earlier saves: retain those earned allocations when the tree changes.
    // New ranks use the current rules; do not change this serialization default.
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 RulesRevision = 0;
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 PaidCost = 0;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueSanctuaryUpgradeRank
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, BlueprintReadOnly) FName UpgradeId;
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 Rank = 0;
    // Retained for save compatibility. Refundable difficulty always has SelectedRank == Rank.
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 SelectedRank = 0;
    // Difficulty only: actual paid prices in purchase order. Refund the last entry, not today's catalog price.
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<int32> PaidCosts;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueCharacterSaveData
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, BlueprintReadOnly) FName CharacterId;
    UPROPERTY(SaveGame, BlueprintReadOnly) int64 CharacterExperience = 0;
    // Legacy v5-v9 storage. v10 migrates these items into Account.Inventory and leaves this empty.
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRogueItem> Inventory;
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FGuid> Equipped;
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRogueTalentPurchase> TalentPurchases;
    UPROPERTY(SaveGame, BlueprintReadOnly) FRoguePendingReroll PendingReroll;
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRogueSanctuaryUpgradeRank> BlessingUpgrades;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueAccountSaveData
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRogueItem> Inventory;
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 Obols = 0;
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FGuid> RewardedRuns;
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FRogueSanctuaryUpgradeRank> DifficultyUpgrades;
};
