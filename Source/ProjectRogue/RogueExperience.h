#pragma once

#include "CoreMinimal.h"

struct PROJECTROGUE_API FRogueExperienceTier
{
    int32 Amount = 1;
    FString Name;
    FLinearColor Color = FLinearColor::White;
    float Width = 35.f;
    float Height = 40.f;
    FIntRect SourceRect = FIntRect(0,0,1,1);
};

struct PROJECTROGUE_API FRogueExperienceWeight
{
    int32 Amount = 1;
    int32 Weight = 0;
};

/** Drop values are independent from the XP required per level and from item rarity. */
namespace RogueExperience
{
    constexpr int32 TierCount = 5;
    constexpr int32 ArtWidth = 1536;
    constexpr int32 ArtHeight = 1024;
    PROJECTROGUE_API const TArray<FRogueExperienceTier>& GetTiers();
    PROJECTROGUE_API const TArray<FRogueExperienceWeight>& GetWeights(int32 EnemyKind);
    PROJECTROGUE_API int32 TierIndexForAmount(int64 Amount);
    PROJECTROGUE_API int32 RollAmount(FRandomStream& Random, int32 EnemyKind);
    PROJECTROGUE_API double ExpectedAmount(int32 EnemyKind);
    // Full-width raw payload scaling. Returns false rather than wrapping an unrepresentable credit.
    PROJECTROGUE_API bool TryScaleCredit(int64 Amount,double Multiplier,double Fraction,int64& OutWhole,double& OutFraction);
}
