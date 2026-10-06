#pragma once

#include "CoreMinimal.h"

// Convert one corresponding unevolved parent hit/tick, never a cast total or
// already converted descendant. Ordinary conditional modifiers belong upstream.
namespace RogueAscensionDamage
{
inline constexpr float Fraction = .10f;
inline float FromParent(float Damage)
{
    return FMath::Max(0.f, Damage) * Fraction;
}
}
