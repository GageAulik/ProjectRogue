#include "RogueDivinity.h"

namespace
{
constexpr int32 MaximumSilverRanks=3;
}

int32 URogueDivinity::SilverVolleyAttacksPerRank(ERogueRarity Rarity)
{
    return Rarity==ERogueRarity::Unique||Rarity==ERogueRarity::Legendary?2:1;
}

int32 URogueDivinity::GetSilverVolleyAttackBonus() const
{
    const int32 Rank=FMath::Clamp(GetRank(TEXT("SilverVolley")),0,MaximumSilverRanks);
    const int32 Fallback=SilverVolleyAttacksPerRank(GetRarity(TEXT("SilverVolley")));
    int32 Total=0;
    for(int32 I=0;I<Rank;++I)
        Total+=SilverVolleyRankGrants.IsValidIndex(I)?SilverVolleyRankGrants[I]:Fallback;
    return Total;
}

int32 URogueDivinity::PreviewSilverVolleyAttackBonus(int32 NextRank,ERogueRarity NextQuality) const
{
    const int32 CurrentRank=FMath::Clamp(GetRank(TEXT("SilverVolley")),0,MaximumSilverRanks);
    NextRank=FMath::Clamp(NextRank,CurrentRank,MaximumSilverRanks);
    return GetSilverVolleyAttackBonus()+(NextRank-CurrentRank)*SilverVolleyAttacksPerRank(NextQuality);
}

void URogueDivinity::RecordSilverVolleyAcquisition(int32 OldRank,ERogueRarity OldQuality,int32 NextRank,ERogueRarity NextQuality)
{
    OldRank=FMath::Clamp(OldRank,0,MaximumSilverRanks);
    NextRank=FMath::Clamp(NextRank,OldRank,MaximumSilverRanks);
    // Direct-rank test fixtures have no acquisition history. Freeze their old
    // effective grants before a promotion changes the fallback quality.
    if(SilverVolleyRankGrants.Num()>OldRank)SilverVolleyRankGrants.SetNum(OldRank);
    while(SilverVolleyRankGrants.Num()<OldRank)
        SilverVolleyRankGrants.Add(SilverVolleyAttacksPerRank(OldQuality));
    while(SilverVolleyRankGrants.Num()<NextRank)
        SilverVolleyRankGrants.Add(SilverVolleyAttacksPerRank(NextQuality));
}
