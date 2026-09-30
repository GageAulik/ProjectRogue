#include "RogueDivinity.h"

int32 URogueDivinity::SilverVolleyAttacksPerRank(ERogueRarity Rarity)
{
    (void)Rarity;
    return 1;
}
int32 URogueDivinity::GetSilverVolleyAttackBonus() const
{
    return GetRank(TEXT("SilverVolley"))>0?1:0;
}
int32 URogueDivinity::PreviewSilverVolleyAttackBonus(int32 NextRank, ERogueRarity NextQuality) const
{
    (void)NextQuality;
    return NextRank>0?1:0;
}
void URogueDivinity::RecordSilverVolleyAcquisition(int32 OldRank, ERogueRarity OldQuality, int32 NextRank, ERogueRarity NextQuality)
{
    // Keep the transient legacy member for compatibility; count is now a bounded total.
    SilverVolleyRankGrants.Reset();
}
