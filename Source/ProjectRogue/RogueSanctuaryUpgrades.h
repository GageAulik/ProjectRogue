#pragma once

#include "CoreMinimal.h"

/** Immutable at descent; changing preparation selections never modifies an active run. */
struct PROJECTROGUE_API FRogueDifficultyEffects
{
    float HealthMultiplier = 1.f;
    float DamageMultiplier = 1.f;
    float MoveSpeedMultiplier = 1.f;
    float EliteFrequencyMultiplier = 1.f;
    int32 ExtraProjectiles = 0;
    float EquipmentRarityWeightBonus = 0.f;
    float OrdinarySpawnRateMultiplier = 1.f;
};

struct PROJECTROGUE_API FRogueSanctuaryUpgradeDefinition
{
    FName Id;
    FString Name;
    FString Description;
    TArray<int32> RankCosts;
    int32 BaseCapacity = 0;
    FRogueDifficultyEffects PerRank;
};

/** Prices, rank limits, starting capacities, difficulty and reward increments share this catalog. */
namespace RogueSanctuaryUpgrades
{
    PROJECTROGUE_API const TArray<FRogueSanctuaryUpgradeDefinition>& DifficultyCatalog();
    PROJECTROGUE_API const TArray<FRogueSanctuaryUpgradeDefinition>& BlessingCatalog();
    PROJECTROGUE_API const FRogueSanctuaryUpgradeDefinition* FindDifficulty(FName Id);
    PROJECTROGUE_API const FRogueSanctuaryUpgradeDefinition* FindBlessing(FName Id);
    // Immutable prices paid by schema-seven saves; deliberately independent of the live catalog.
    PROJECTROGUE_API const TArray<int32>* VersionSevenDifficultyPrices(FName Id);
    PROJECTROGUE_API void AddDifficultyRank(FRogueDifficultyEffects& Result, const FRogueSanctuaryUpgradeDefinition& Definition, int32 Rank);
}
