#include "RogueDivinity.h"
#include "RogueRunReport.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueSanctuaryUpgrades.h"
#include "RoguePowerEvolution.h"

void URogueDivinity::StartRunChoices()
{
    ChoiceCharges.Reset(); BanishedPowers.Reset(); LockedOffers.Reset(); ChoiceGeneration=0;
    SourceGenerations[0]=SourceGenerations[1]=0;ScrollChoiceDrafts.Reset();
    ChoiceSource=ERogueChoiceSource::LevelUp;ChoiceRewardId=NAME_None;
    if(Mode){Mode->BoonChoices.Reset();Mode->BoonChoiceRarities.Reset();}
    for(const auto& D:RogueSanctuaryUpgrades::BlessingCatalog())
        ChoiceCharges.Add(D.Id,Mode&&Mode->Progression?
            Mode->Progression->GetBlessingCapacity(Mode->Progression->GetActiveCharacterId(),D.Id):0);
}

int32 URogueDivinity::GetChoiceCharges(FName Id) const
{ return ChoiceCharges.FindRef(Id); }

int32 URogueDivinity::GetOfferedRank(int32 Slot) const
{
    if(!Mode || !Mode->BoonChoices.IsValidIndex(Slot) || !GetDefinitions().IsValidIndex(Mode->BoonChoices[Slot])) return 0;
    const int32 Index=Mode->BoonChoices[Slot];
    return GetNextRank(Index);
}

bool URogueDivinity::IsChoiceLocked(int32 Slot) const
{
    if(!Mode || !Mode->BoonChoices.IsValidIndex(Slot) || !Mode->BoonChoiceRarities.IsValidIndex(Slot) ||
        !GetDefinitions().IsValidIndex(Mode->BoonChoices[Slot])) return false;
    const FName Id=GetDefinitions()[Mode->BoonChoices[Slot]].Id;
    if(!HasMeaningfulUpgrade(Mode->BoonChoices[Slot],Mode->BoonChoiceRarities[Slot]))return false;
    return LockedOffers.ContainsByPredicate([&](const FLockedBlessingOffer& Offer)
    { return Offer.Source==ChoiceSource && Offer.PowerId==Id && Offer.Rank==GetOfferedRank(Slot) && Offer.Rarity==Mode->BoonChoiceRarities[Slot] && Offer.LastGeneration>=ChoiceGeneration; });
}

FString URogueDivinity::GetChoiceActionReason(int32 Slot,FName ChargeId) const
{
    if(!Mode || Mode->Phase!=ERoguePhase::ChoosingBoon || Mode->bRunOverviewOpen) return TEXT("Choose a blessing first.");
    if(!Mode->BoonChoices.IsValidIndex(Slot) || !Mode->BoonChoiceRarities.IsValidIndex(Slot) || !IsEligibleForChoice(Mode->BoonChoices[Slot],ChoiceSource)) return TEXT("This blessing is unavailable.");
    const int32 Index=Mode->BoonChoices[Slot]; const ERogueRarity Offered=Mode->BoonChoiceRarities[Slot];
    if(RoguePowerEvolution::Find(GetDefinitions()[Index].Id)&&Offered!=ERogueRarity::Common)return TEXT("This upgrade has one fixed effect.");
    if(!HasMeaningfulUpgrade(Index,Offered))return TEXT("This blessing is unavailable.");
    if(IsChoiceLocked(Slot))
    {
        const FName Id=GetDefinitions()[Index].Id;
        const bool bCanRenew=ChargeId==TEXT("BlessingLock") && LockedOffers.ContainsByPredicate([&](const FLockedBlessingOffer& Offer)
        { return Offer.Source==ChoiceSource && Offer.PowerId==Id && Offer.LastGeneration==ChoiceGeneration; });
        if(!bCanRenew) return TEXT("This blessing is already locked.");
    }
    if(GetChoiceCharges(ChargeId)<=0)
    {
        if(ChargeId==TEXT("BlessingBanish")) return TEXT("No banishes remaining.");
        if(ChargeId==TEXT("BlessingLock")) return TEXT("No locks remaining.");
        return TEXT("No rerolls remaining.");
    }
    return FString();
}

FString URogueDivinity::GetRerollChoicesReason() const
{
    if(!Mode || Mode->Phase!=ERoguePhase::ChoosingBoon || Mode->bRunOverviewOpen || Mode->BoonChoices.IsEmpty()) return TEXT("Choose a blessing first.");
    if(GetChoiceCharges(TEXT("BlessingReroll"))<=0) return TEXT("No rerolls remaining.");
    bool bUnlocked=false;
    for(int32 Slot=0;Slot<Mode->BoonChoices.Num();++Slot) bUnlocked|=!IsChoiceLocked(Slot);
    if(!bUnlocked) return TEXT("All blessings are locked.");
    bool bDifferentPossible=false;
    for(int32 Index=0;Index<GetDefinitions().Num();++Index)
    {
        if(!IsEligibleForChoice(Index,ChoiceSource)) continue;
        const int32 Slot=Mode->BoonChoices.IndexOfByKey(Index);
        if(Slot==INDEX_NONE) { bDifferentPossible=true; break; }
        if(IsChoiceLocked(Slot)) continue;
        const auto& Definition=GetDefinitions()[Index];
        const int32 Minimum=RoguePowerEvolution::Find(Definition.Id)?0:int(GetRarity(Definition.Id));
        for(int32 Q=Minimum;Q<=int(ERogueRarity::Legendary);++Q)
            if(HasMeaningfulUpgrade(Index,static_cast<ERogueRarity>(Q))&&
                (!Mode->BoonChoiceRarities.IsValidIndex(Slot)||Q!=int(Mode->BoonChoiceRarities[Slot])))
            {bDifferentPossible=true;break;}
        if(bDifferentPossible)break;
    }
    if(!bDifferentPossible) return TEXT("No different blessings are available.");
    return FString();
}

FString URogueDivinity::GetBanishChoiceReason(int32 Slot) const
{
    const FString Reason=GetChoiceActionReason(Slot,TEXT("BlessingBanish"));
    if(!Reason.IsEmpty()) return Reason;
    if(!CanFillPowerSlotsAfterBanish(GetDefinitions()[Mode->BoonChoices[Slot]].Id))
        return TEXT("Keep enough available powers to fill all six slots.");
    if(Mode->BoonChoices.Num()==1)
    {
        const int32 Removed=Mode->BoonChoices[Slot];
        bool bAlternative=false;
        for(int32 Index=0;Index<GetDefinitions().Num();++Index) bAlternative|=Index!=Removed && IsEligibleForChoice(Index,ChoiceSource);
        if(!bAlternative) return TEXT("Keep the last available blessing.");
    }
    return FString();
}

FString URogueDivinity::GetLockChoiceReason(int32 Slot) const
{
    const FString Reason=GetChoiceActionReason(Slot,TEXT("BlessingLock"));
    if(!Reason.IsEmpty())return Reason;
    if(ChoiceSource==ERogueChoiceSource::PowerScroll&&GetAcquiredPowerCount()>=MaximumAcquiredPowers-1)
        return TEXT("No further Power Scroll choice remains.");
    return FString();
}

bool URogueDivinity::RerollChoices()
{
    if(!GetRerollChoicesReason().IsEmpty()) return false;
    const auto Previous=Mode->BoonChoices; const auto PreviousRarities=Mode->BoonChoiceRarities;
    const FRandomStream PreviousRandom=Mode->RunRandom;
    GenerateChoiceSet({},true);
    bool bChanged=Previous.Num()!=Mode->BoonChoices.Num();
    for(int32 Slot=0;Slot<Mode->BoonChoices.Num();++Slot)
    {
        const int32 OldSlot=Previous.IndexOfByKey(Mode->BoonChoices[Slot]);
        bChanged|=!PreviousRarities.IsValidIndex(OldSlot) || PreviousRarities[OldSlot]!=Mode->BoonChoiceRarities[Slot];
    }
    if(Mode->BoonChoices.IsEmpty() || !bChanged)
    {
        Mode->BoonChoices=Previous; Mode->BoonChoiceRarities=PreviousRarities;
        // A small pool can randomly reproduce every offer. Resolve one actual alternative
        // deterministically instead of restoring the RNG and repeating that no-op forever.
        for(int32 Slot=0;Slot<Previous.Num()&&!bChanged;++Slot)
        {
            if(IsChoiceLocked(Slot)) continue;
            for(int32 Index=0;Index<GetDefinitions().Num();++Index)
            {
                if(Previous.Contains(Index)||!IsEligibleForChoice(Index,ChoiceSource)) continue;
                const auto& Definition=GetDefinitions()[Index];
                const int32 Minimum=RoguePowerEvolution::Find(Definition.Id)?0:int(GetRarity(Definition.Id));
                for(int32 Q=Minimum;Q<=int(ERogueRarity::Legendary);++Q)
                    if(HasMeaningfulUpgrade(Index,static_cast<ERogueRarity>(Q)))
                    {Mode->BoonChoices[Slot]=Index;Mode->BoonChoiceRarities[Slot]=static_cast<ERogueRarity>(Q);bChanged=true;break;}
                if(bChanged)break;
            }
            if(bChanged) break;
            const int32 Index=Previous[Slot]; const auto& Definition=GetDefinitions()[Index];
            const int32 Minimum=RoguePowerEvolution::Find(Definition.Id)?0:int(GetRarity(Definition.Id));
            for(int32 Rarity=Minimum;Rarity<=int(ERogueRarity::Legendary);++Rarity)
                if(Rarity!=int(PreviousRarities[Slot])&&HasMeaningfulUpgrade(Index,static_cast<ERogueRarity>(Rarity)))
                { Mode->BoonChoiceRarities[Slot]=static_cast<ERogueRarity>(Rarity); bChanged=true; break; }
        }
        if(!bChanged) { Mode->RunRandom=PreviousRandom; return false; }
    }
    --ChoiceCharges.FindChecked(TEXT("BlessingReroll")); CacheScrollDraft();
    if(Mode->RunReport)
    {
        const FName Source=ChoiceSource==ERogueChoiceSource::PowerScroll?TEXT("power_scroll"):TEXT("level_up");
        Mode->RunReport->RecordChoiceAction(TEXT("choices_rerolled"),Source,ChoiceRewardId);
        Mode->RunReport->RecordChoiceOffers(Source,ChoiceRewardId,ChoiceGeneration);
    }
    return true;
}

bool URogueDivinity::BanishChoice(int32 Slot)
{
    if(!GetBanishChoiceReason(Slot).IsEmpty()) return false;
    const auto Previous=Mode->BoonChoices; const auto PreviousRarities=Mode->BoonChoiceRarities;
    const FRandomStream PreviousRandom=Mode->RunRandom;
    const FName Id=GetDefinitions()[Mode->BoonChoices[Slot]].Id;
    BanishedPowers.Add(Id);
    Mode->BoonChoices.RemoveAt(Slot); Mode->BoonChoiceRarities.RemoveAt(Slot);
    TSet<int32> Preserved;
    for(int32 Index:Mode->BoonChoices) Preserved.Add(Index);
    GenerateChoiceSet(Preserved,false);
    if(Mode->BoonChoices.IsEmpty())
    {
        BanishedPowers.Remove(Id); Mode->BoonChoices=Previous; Mode->BoonChoiceRarities=PreviousRarities;
        Mode->RunRandom=PreviousRandom; return false;
    }
    --ChoiceCharges.FindChecked(TEXT("BlessingBanish")); CacheScrollDraft();
    if(Mode->RunReport)
    {
        const FName Source=ChoiceSource==ERogueChoiceSource::PowerScroll?TEXT("power_scroll"):TEXT("level_up");
        Mode->RunReport->RecordChoiceAction(TEXT("choice_banished"),Source,ChoiceRewardId,Id);
        Mode->RunReport->RecordChoiceOffers(Source,ChoiceRewardId,ChoiceGeneration);
    }
    return true;
}

bool URogueDivinity::LockChoice(int32 Slot)
{
    if(!GetLockChoiceReason(Slot).IsEmpty()) return false;
    FLockedBlessingOffer Offer;
    Offer.PowerId=GetDefinitions()[Mode->BoonChoices[Slot]].Id; Offer.Rank=GetOfferedRank(Slot);
    Offer.Rarity=Mode->BoonChoiceRarities[Slot]; Offer.LastGeneration=SourceGenerations[int32(ChoiceSource)]+1;
    Offer.Source=ChoiceSource;
    if(auto* Existing=LockedOffers.FindByPredicate([&](const FLockedBlessingOffer& Previous){return Previous.Source==ChoiceSource&&Previous.PowerId==Offer.PowerId;})) *Existing=Offer;
    else LockedOffers.Add(Offer);
    --ChoiceCharges.FindChecked(TEXT("BlessingLock")); CacheScrollDraft();
    if(Mode->RunReport)Mode->RunReport->RecordChoiceAction(TEXT("choice_locked"),
        ChoiceSource==ERogueChoiceSource::PowerScroll?TEXT("power_scroll"):TEXT("level_up"),ChoiceRewardId,Offer.PowerId);
    return true;
}
