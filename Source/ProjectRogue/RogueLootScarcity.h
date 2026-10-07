#pragma once
#include "CoreMinimal.h"

namespace RogueLootScarcity
{
// Preserve fixed boss/trial contracts. Fifteen percent at base and density
// normalization keep maximum Restless Host at ten percent of its old rate.
inline constexpr float RandomGearMultiplier=.15f;
inline constexpr float OrdinaryGearChance=.0125f*RandomGearMultiplier;
inline constexpr float EliteGearChance=.45f*RandomGearMultiplier;
inline constexpr float ChestGearChance=.18f*RandomGearMultiplier;
inline constexpr float TrialGearChance=.3f*RandomGearMultiplier;
// Split the former combined ordinary heart/magnet budget evenly.
inline constexpr float HeartChance=.0007f;
inline constexpr float MagnetChance=HeartChance;
inline constexpr float EliteHeartMultiplier=3.f;
inline float DensityAdjusted(float Chance,float SpawnMultiplier)
{
    return FMath::Clamp(Chance/FMath::Max(1.f,SpawnMultiplier),0.f,1.f);
}
inline float RecoveryDropChance(float BaseChance,bool bMajor,float SpawnMultiplier,float Bonus=1.f)
{
    return DensityAdjusted(BaseChance*FMath::Max(0.f,Bonus)*(bMajor?EliteHeartMultiplier:1.f),SpawnMultiplier);
}
inline float EquipmentVisualSize(bool bNamed){return bNamed?63.f:58.f;}
}
