#pragma once

#include "RogueProgression.h"

// Fixture construction only. Every allocated rank passes the production purchase
// rules; this helper neither assigns ranks directly nor grants extra points.
namespace RogueTalentFixtures
{
    inline bool FundEarlierTiers(URogueProgression* Profile,int32 Target,FName Excluded=NAME_None)
    {
        const auto& Catalog=URogueProgression::GetTalents();
        if(!Profile||!Catalog.IsValidIndex(Target))return false;
        const auto& Goal=Catalog[Target];
        while(Profile->GetEarlierTierSpentPoints(Goal.Tier)<Goal.RequiredPointsSpent)
        {
            bool Advanced=false;
            for(int32 Candidate:Profile->GetActiveTalentIndices())
            {
                const auto& Node=Catalog[Candidate];
                if(Node.Tier>=Goal.Tier||Node.bKeystone||Node.Id==Excluded||!Profile->CanBuyTalent(Candidate))continue;
                Advanced=Profile->BuyTalent(Candidate);if(Advanced)break;
            }
            if(!Advanced)return false;
        }
        return true;
    }

    inline bool PrepareNextRank(URogueProgression* Profile,int32 Target,int32 Depth=0)
    {
        const auto& Catalog=URogueProgression::GetTalents();
        if(!Profile||!Catalog.IsValidIndex(Target)||Depth>Catalog.Num())return false;
        for(FName Id:Catalog[Target].PrerequisiteIds)
        {
            const int32 Parent=URogueProgression::FindTalentIndex(Id);
            if(!Catalog.IsValidIndex(Parent))return false;
            while(Profile->GetTalentRank(Id)<Catalog[Parent].MaxRank)
                if(!PrepareNextRank(Profile,Parent,Depth+1)||!Profile->BuyTalent(Parent))return false;
        }
        return FundEarlierTiers(Profile,Target)&&Profile->CanBuyTalent(Target);
    }

    inline bool BuyThroughRank(URogueProgression* Profile,int32 Target,int32 Rank=1)
    {
        const auto& Catalog=URogueProgression::GetTalents();
        if(!Profile||!Catalog.IsValidIndex(Target))return false;
        while(Profile->GetTalentRank(Catalog[Target].Id)<Rank)
            if(!PrepareNextRank(Profile,Target)||!Profile->BuyTalent(Target))return false;
        return true;
    }
}
