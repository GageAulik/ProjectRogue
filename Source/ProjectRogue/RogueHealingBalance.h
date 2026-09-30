#pragma once

#include "CoreMinimal.h"

// Authored healing is expressed in Life, never a fraction of Maximum Life.
// Quantize discrete rewards only; continuous regeneration keeps its full delta.
namespace RogueHealingBalance
{
    constexpr float KillCooldown = 8.f;
    constexpr float DodgeCooldown = 12.f;
    constexpr float TalentMaximum = .5f;
    constexpr float ShrineLife = 20.f;
    constexpr float WorldSacrificeLife = 10.f;
    inline float Discrete(float Amount, float Maximum = .5f)
    {
        if(!FMath::IsFinite(Amount)||Amount<=0.f)return 0.f;
        return FMath::Clamp(FMath::RoundToFloat(Amount*10.f)*.1f,.1f,Maximum);
    }
}
