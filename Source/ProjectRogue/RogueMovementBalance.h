#pragma once

#include "CoreMinimal.h"
#include "RogueTypes.h"

/** One budget for all ordinary movement sources. Inputs are fractions of character base speed. */
namespace RogueMovementBalance
{
    constexpr float MaximumSustainedBonus = .50f;
    constexpr float MaximumTemporaryBonus = .20f;
    constexpr float SpeedBuffDuration = 1.5f;
    constexpr int32 DodgeCapacity = 1;
    constexpr float BaseDodgeRecharge = 6.f;
    constexpr float MinimumDodgeRecharge = 3.5f;

    inline float SustainedBonus(float Raw)
    {
        Raw = FMath::Max(0.f, Raw);
        // Full value through +20%, half value for the next +40%, then quarter value.
        return FMath::Min(MaximumSustainedBonus, FMath::Min(Raw, .20f) +
            FMath::Clamp(Raw - .20f, 0.f, .40f) * .5f + FMath::Max(0.f, Raw - .60f) * .25f);
    }

    inline void Resolve(FRogueStats& Stats)
    {
        if (Stats.MovementBaseSpeed <= 0.f) Stats.MovementBaseSpeed = Stats.MoveSpeed;
        const float Bonus = SustainedBonus(Stats.MovementBonus) +
            FMath::Clamp(Stats.MovementTemporaryBonus, 0.f, MaximumTemporaryBonus);
        Stats.MoveSpeed = Stats.MovementBaseSpeed * FMath::Max(.35f, 1.f + Bonus - Stats.MovementPenalty);
    }

    inline void AddSustained(FRogueStats& Stats, float Fraction)
    {
        if (Fraction >= 0.f) Stats.MovementBonus += Fraction;
        else Stats.MovementPenalty -= Fraction;
        Resolve(Stats);
    }

    inline void AddTemporary(FRogueStats& Stats, float Fraction)
    {
        Stats.MovementTemporaryBonus += FMath::Max(0.f, Fraction);
        Resolve(Stats);
    }

    inline float DodgeRecharge(const FRogueStats& Stats, float BaseSeconds = BaseDodgeRecharge)
    {
        // Stamina has diminishing recovery value; power cooldown is not dodge recharge.
        const float ExtraStamina = FMath::Max(0.f, Stats.MaxStamina - 100.f);
        const float StaminaBonus = ExtraStamina / (100.f + ExtraStamina);
        const float StaminaPenalty = FMath::Max(0.f, 100.f - Stats.MaxStamina) / 100.f;
        const float RechargeBonus = FMath::Max(-.5f, 1.f - Stats.DodgeCostMultiplier);
        return FMath::Clamp(BaseSeconds * (1.f + StaminaPenalty) /
            FMath::Max(.5f, 1.f + StaminaBonus + RechargeBonus), MinimumDodgeRecharge, 10.f);
    }
}
