#pragma once

#include "RogueCombatTypes.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"

/** The source request is shared by newly harvested, queued and living spirits.
 * Global owner summon stats are applied once by ARogueSummon::EffectiveRequest. */
namespace RogueSoulHarvest
{
// This source has a small recruitment reserve, not a shared army capacity.
// Offensive cadence still governs every spirit's attacks; it cannot accelerate
// recruitment enough for killing crowds to multiply the host without bound.
inline constexpr int32 StoredSoulLimit=8;
inline constexpr int32 SoulsPerGroup=4;
inline constexpr float GroupRecruitmentInterval=2.f;

inline FRogueSummonRequest Request(const URogueDivinity* Powers,const ARogueGameMode* Mode)
{
    FRogueSummonRequest R;R.Kind=ERogueSummonKind::Ghost;R.SourceId=TEXT("SoulHarvest");
    if(!Powers||!Mode)return R;
    const float Area=Powers->GetPowerAreaMultiplier(R.SourceId);
    R.Damage=(10.f+Mode->Level*.45f)*(1.f+.1f*Powers->GetValue(R.SourceId))*
        (Powers->GetRank(TEXT("ProcessionOfStyx"))?1.15f:1.f)*Powers->GetSummonPowerDamageMultiplier(R.SourceId);
    R.Duration=10.f*Area;R.MaxHealth=35.f*Area;R.AttackRange*=Area;
    R.AttackInterval*=Powers->GetPowerTempoMultiplier(R.SourceId);R.bMagical=true;R.MoveSpeed=500.f;
    return R;
}
}
