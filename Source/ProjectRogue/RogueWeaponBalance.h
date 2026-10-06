#pragma once

#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

/** Shared safeguards for primary cycles and their subordinate echoes. */
namespace RogueWeaponBalance
{
// This prevents division/timer failures without imposing a practical balance cap.
constexpr float TechnicalIntervalSafeguard = .001f;
constexpr float MinimumEchoInterval = TechnicalIntervalSafeguard;
constexpr float PierceRetention = .75f;
constexpr int32 MaximumProjectiles = 5;
constexpr int32 MaximumMeleeEchoes = 1;
// Applied at basic-weapon resolution only. Unspecified identity requests the
// geometric weapon profile without character pacing (legacy pure callers).
inline float CharacterIntervalMultiplier(FName CharacterId)
{
#if WITH_DEV_AUTOMATION_TESTS
    // Audit-only control arm isolates Ascension changes from weapon-trigger
    // frequency. This path is compiled out of packaged shipping gameplay.
    if(FParse::Param(FCommandLine::Get(),TEXT("RogueLegacyWeaponPacing")))return 1.f;
#endif
    if(CharacterId.IsNone())return 1.f;
    return CharacterId==TEXT("FallenHoplite")?4.f/3.f:2.f;
}
inline float PermanentAttackSpeed(float RawPercent, float DrawbackPercent = 0.f)
{
    const float Positive = FMath::Max(0.f, RawPercent);
    const float Effective = FMath::Min(20.f, Positive) + FMath::Max(0.f, Positive - 20.f) * .5f;
    return FMath::Max(-60.f, Effective + FMath::Min(0.f, RawPercent) + FMath::Min(0.f, DrawbackPercent));
}
inline float FinalInterval(float Seconds, int32 Echoes = 0)
{
    // Echoes fit within this cycle or coalesce at release; they never slow it.
    return FMath::Max(Seconds, TechnicalIntervalSafeguard);
}
inline bool StaggerEchoes(float Cycle, int32 Echoes)
{
    return Echoes > 0;
}
inline float SecondaryDamage(float SilverValue = 0.f)
{
    // Compatibility helper for older callers. Echo damage is a single,
    // uncapped additive stat; Silver Volley contributes two points per value.
    return .5f + .02f * FMath::Max(0.f, SilverValue);
}
}
