#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueSanctuaryUpgrades.h"

void URogueDivinity::StartRunChoices()
{
    ChoiceCharges.Reset(); BanishedPowers.Reset(); LockedOffers.Reset(); ChoiceGeneration=0;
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
    return FMath::Min(Mode->BoonRank(Index)+1,GetDefinitions()[Index].MaxRank);
}

bool URogueDivinity::IsChoiceLocked(int32 Slot) const
{
    if(!Mode || !Mode->BoonChoices.IsValidIndex(Slot) || !Mode->BoonChoiceRarities.IsValidIndex(Slot) ||
        !GetDefinitions().IsValidIndex(Mode->BoonChoices[Slot])) return false;
    const FName Id=GetDefinitions()[Mode->BoonChoices[Slot]].Id;
    return LockedOffers.ContainsByPredicate([&](const FLockedBlessingOffer& Offer)
    { return Offer.PowerId==Id && Offer.Rank==GetOfferedRank(Slot) && Offer.Rarity==Mode->BoonChoiceRarities[Slot] && Offer.LastGeneration>=ChoiceGeneration; });
}

FString URogueDivinity::GetChoiceActionReason(int32 Slot,FName ChargeId) const
{
    if(!Mode || Mode->Phase!=ERoguePhase::ChoosingBoon || Mode->bRunOverviewOpen) return TEXT("Choose a blessing first.");
    if(!Mode->BoonChoices.IsValidIndex(Slot) || !Mode->BoonChoiceRarities.IsValidIndex(Slot) || !IsEligible(Mode->BoonChoices[Slot])) return TEXT("This blessing is unavailable.");
    const int32 Index=Mode->BoonChoices[Slot]; const ERogueRarity Offered=Mode->BoonChoiceRarities[Slot];
    if(!Mode->BoonRanks.IsValidIndex(Index) || !Mode->BoonRarities.IsValidIndex(Index) || int(Offered)>int(ERogueRarity::Legendary) ||
        (Mode->BoonRank(Index)>=GetDefinitions()[Index].MaxRank && int(Offered)<=int(Mode->BoonRarities[Index]))) return TEXT("This blessing is unavailable.");
    if(IsChoiceLocked(Slot))
    {
        const FName Id=GetDefinitions()[Index].Id;
        const bool bCanRenew=ChargeId==TEXT("BlessingLock") && LockedOffers.ContainsByPredicate([&](const FLockedBlessingOffer& Offer)
        { return Offer.PowerId==Id && Offer.LastGeneration==ChoiceGeneration; });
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
        if(!IsEligible(Index)) continue;
        const int32 Slot=Mode->BoonChoices.IndexOfByKey(Index);
        if(Slot==INDEX_NONE) { bDifferentPossible=true; break; }
        if(IsChoiceLocked(Slot)) continue;
        // The exact legal rarity interval matters: an already-Legendary power's
        // next rank also has only one rarity, even when its rank is not capped.
        const auto& Definition=GetDefinitions()[Index];
        const int32 Minimum=Definition.bLegendaryOnly?int(ERogueRarity::Legendary):
            int(GetRarity(Definition.Id))+(Mode->BoonRank(Index)>=Definition.MaxRank?1:0);
        if(Minimum<int(ERogueRarity::Legendary) || (Mode->BoonChoiceRarities.IsValidIndex(Slot)&&Minimum!=int(Mode->BoonChoiceRarities[Slot])))
        { bDifferentPossible=true; break; }
    }
    if(!bDifferentPossible) return TEXT("No different blessings are available.");
    return FString();
}

FString URogueDivinity::GetBanishChoiceReason(int32 Slot) const
{
    const FString Reason=GetChoiceActionReason(Slot,TEXT("BlessingBanish"));
    if(!Reason.IsEmpty()) return Reason;
    if(Mode->BoonChoices.Num()==1)
    {
        const int32 Removed=Mode->BoonChoices[Slot];
        bool bAlternative=false;
        for(int32 Index=0;Index<GetDefinitions().Num();++Index) bAlternative|=Index!=Removed && IsEligible(Index);
        if(!bAlternative) return TEXT("Keep the last available blessing.");
    }
    return FString();
}

FString URogueDivinity::GetLockChoiceReason(int32 Slot) const
{ return GetChoiceActionReason(Slot,TEXT("BlessingLock")); }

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
                if(Previous.Contains(Index)||!IsEligible(Index)) continue;
                const auto& Definition=GetDefinitions()[Index];
                const int32 Minimum=Definition.bLegendaryOnly?int(ERogueRarity::Legendary):
                    int(GetRarity(Definition.Id))+(Mode->BoonRank(Index)>=Definition.MaxRank?1:0);
                if(Minimum>int(ERogueRarity::Legendary)) continue;
                Mode->BoonChoices[Slot]=Index; Mode->BoonChoiceRarities[Slot]=static_cast<ERogueRarity>(Minimum);
                bChanged=true; break;
            }
            if(bChanged) break;
            const int32 Index=Previous[Slot]; const auto& Definition=GetDefinitions()[Index];
            const int32 Minimum=Definition.bLegendaryOnly?int(ERogueRarity::Legendary):
                int(GetRarity(Definition.Id))+(Mode->BoonRank(Index)>=Definition.MaxRank?1:0);
            for(int32 Rarity=Minimum;Rarity<=int(ERogueRarity::Legendary);++Rarity)
                if(Rarity!=int(PreviousRarities[Slot]))
                { Mode->BoonChoiceRarities[Slot]=static_cast<ERogueRarity>(Rarity); bChanged=true; break; }
        }
        if(!bChanged) { Mode->RunRandom=PreviousRandom; return false; }
    }
    --ChoiceCharges.FindChecked(TEXT("BlessingReroll")); return true;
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
    --ChoiceCharges.FindChecked(TEXT("BlessingBanish")); return true;
}

bool URogueDivinity::LockChoice(int32 Slot)
{
    if(!GetLockChoiceReason(Slot).IsEmpty()) return false;
    FLockedBlessingOffer Offer;
    Offer.PowerId=GetDefinitions()[Mode->BoonChoices[Slot]].Id; Offer.Rank=GetOfferedRank(Slot);
    Offer.Rarity=Mode->BoonChoiceRarities[Slot]; Offer.LastGeneration=ChoiceGeneration+1;
    if(auto* Existing=LockedOffers.FindByPredicate([&](const FLockedBlessingOffer& Previous){return Previous.PowerId==Offer.PowerId;})) *Existing=Offer;
    else LockedOffers.Add(Offer);
    --ChoiceCharges.FindChecked(TEXT("BlessingLock")); return true;
}
