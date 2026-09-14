#pragma once

#include "CoreMinimal.h"
#include "RogueTypes.h"

struct FRogueTalentLink
{
    int32 Parent = INDEX_NONE;
    int32 Child = INDEX_NONE;
    TArray<FVector2D> Points;
};

/** Explicit vertical prerequisites only. Coordinates are before pan and zoom. */
namespace RogueTalentLinks
{
    constexpr float ArrowHalfWidth = 16.f;
    constexpr float ArrowTopInset = 12.f;
    constexpr float ArrowBottomInset = 8.f;
    const TArray<FRogueTalentLink>& ForCharacter(FName Character);
    bool CrossesNode(FVector2D A, FVector2D B, FVector2D Center, float HalfSize = 33.f);
}
