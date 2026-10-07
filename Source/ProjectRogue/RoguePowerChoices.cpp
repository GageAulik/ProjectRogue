#include "RogueDivinity.h"
#include "RogueNumberFormatting.h"
#include "RogueHealingBalance.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueHero.h"
#include "RogueDamage.h"
#include "RogueRunReport.h"
#include "RoguePowerEvolution.h"
#include "RoguePowerAscension.h"
#include "RogueWeaponBalance.h"
#include "RogueSoulHarvest.h"

namespace
{
// Shared by current eligibility and the banish reachability check. These rules
// only depend on ownership, so considering future levels cannot bypass a gate.
bool MeetsOwnershipRequirements(const TArray<FRogueBoonDefinition>& Defs,int32 I,const TArray<int32>& Ranks,int32 Level)
{
    if(!Defs.IsValidIndex(I))return false;
    const auto RankAt=[&](int32 Index){return Ranks.IsValidIndex(Index)?Ranks[Index]:0;};
    const auto Rank=[&](FName Id){return RankAt(URogueDivinity::FindPower(Id));};
    const auto& D=Defs[I];
    if(D.Prerequisite>=0 && RankAt(D.Prerequisite)<=0)return false;
    const bool bArmy=Rank(TEXT("AsphodelLegion"))||Rank(TEXT("ShadesOfStyx"))||Rank(TEXT("OssuaryArchers"))||Rank(TEXT("GraveCaptain"))||Rank(TEXT("AlphaPack"))||Rank(TEXT("SoulHarvest"));
    if((I==40 || I==42 || I==43 || D.Id==TEXT("PackBond"))&&!bArmy)return false;
    if(D.Id==TEXT("WildGrowth")&&!Rank(TEXT("Thornlash"))&&!Rank(TEXT("BirdSwarm"))&&!Rank(TEXT("StoneWard")))return false;
    if(D.Id==TEXT("WildConcord"))
    {
        int32 Active=0;
        for(FName Id:{FName(TEXT("AlphaPack")),FName(TEXT("Thornlash")),FName(TEXT("BirdSwarm")),FName(TEXT("StoneWard"))}) Active+=Rank(Id)>0?1:0;
        if(Active<2)return false;
    }
    if(D.bLegendaryOnly)
    {
        if(Level<10)return false;
        int Owned=0;for(int J=0;J<Defs.Num();++J)if(Defs[J].SchoolIndex==D.SchoolIndex&&RankAt(J)>0)++Owned;
        if(Owned<2 || RankAt(I)>=D.MaxRank)return false;
    }
    return true;
}
}

bool URogueDivinity::IsEligible(int32 I) const
{
    const auto& Defs=GetDefinitions(); if(!Mode||!Defs.IsValidIndex(I))return false;
    const auto& D=Defs[I];
    if(BanishedPowers.Contains(D.Id))return false;
    if(GetCategory(D.Id)==ERoguePowerCategory::Power&&Mode->BoonRank(I)==0&&GetAcquiredPowerCount()>=MaximumAcquiredPowers)return false;
    if(!IsUpgradeEligible(D.Id)||!MeetsOwnershipRequirements(Defs,I,Mode->BoonRanks,Mode->Level))return false;
    // Spear jumps scale by rank; its native 75% retention already meets the
    // weapon-chain ceiling. A rarity-only promotion would spend a choice for no gain.
    if(D.Id==TEXT("Ricochet")&&Mode->Hero&&Mode->Hero->GetActiveWeapon()==ERogueWeapon::Spear&&Mode->BoonRank(I)>=D.MaxRank)return false;
    for(int32 Q=0;Q<=int(ERogueRarity::Legendary);++Q)
        if(HasMeaningfulUpgrade(I,static_cast<ERogueRarity>(Q)))return true;
    return false;
}

bool URogueDivinity::IsEligibleForChoice(int32 I,ERogueChoiceSource Source) const
{
    if(!IsEligible(I))return false;
    const bool bNewPower=GetCategory(GetDefinitions()[I].Id)==ERoguePowerCategory::Power&&Mode->BoonRank(I)==0;
    return Source==ERogueChoiceSource::PowerScroll?bNewPower:!bNewPower;
}

bool URogueDivinity::CanFillPowerSlotsAfterBanish(FName Banned) const
{
    if(!Mode)return false;
    const auto& Defs=GetDefinitions();
    TArray<int32> PossibleRanks=Mode->BoonRanks;
    PossibleRanks.SetNumZeroed(Defs.Num());
    int32 Count=GetAcquiredPowerCount();
    // Ownership prerequisites are monotonic. Build a real witness sequence of
    // remaining acquisitions, including passive prerequisites between scrolls.
    // Future mastery completions are not assumed by this safety check.
    bool bChanged=true;
    while(Count<MaximumAcquiredPowers&&bChanged)
    {
        bChanged=false;
        for(int32 I=0;I<Defs.Num();++I)
        {
            const auto& D=Defs[I];
            if(PossibleRanks[I]>0||D.Id==Banned||BanishedPowers.Contains(D.Id))continue;
            if(!MeetsOwnershipRequirements(Defs,I,PossibleRanks,FMath::Max(10,Mode->Level)))continue;
            const auto Category=GetCategory(D.Id);
            if(Category==ERoguePowerCategory::WeaponUpgrade&&!IsUpgradeEligible(D.Id))continue;
            if(!GetMasteryRequirement(D.Id).IsNone()&&!IsUpgradeEligible(D.Id))continue;
            if(!RoguePowerEvolution::MeetsCapabilities(D.Id,[&](FName Id){const int32 J=FindPower(Id);return PossibleRanks.IsValidIndex(J)?PossibleRanks[J]:0;}))continue;
            PossibleRanks[I]=1;bChanged=true;
            if(Category==ERoguePowerCategory::Power&&++Count>=MaximumAcquiredPowers)return true;
        }
    }
    return Count>=MaximumAcquiredPowers;
}

void URogueDivinity::CacheScrollDraft()
{
    if(!Mode||ChoiceSource!=ERogueChoiceSource::PowerScroll||ChoiceRewardId.IsNone())return;
    auto& Draft=ScrollChoiceDrafts.FindOrAdd(ChoiceRewardId);
    Draft.Choices=Mode->BoonChoices;Draft.Rarities=Mode->BoonChoiceRarities;Draft.Generation=ChoiceGeneration;
}

void URogueDivinity::SuspendChoices()
{
    if(Mode&&Mode->RunReport&&!Mode->BoonChoices.IsEmpty())
        Mode->RunReport->RecordChoiceAction(TEXT("choices_suspended"),ChoiceSource==ERogueChoiceSource::PowerScroll?TEXT("power_scroll"):TEXT("level_up"),ChoiceRewardId);
    CacheScrollDraft();
    if(Mode){Mode->BoonChoices.Reset();Mode->BoonChoiceRarities.Reset();}
    ChoiceRewardId=NAME_None;ChoiceSource=ERogueChoiceSource::LevelUp;
    ChoiceGeneration=SourceGenerations[int32(ChoiceSource)];
}

void URogueDivinity::GenerateChoices(ERogueChoiceSource Source,FName RewardId)
{
    if(!Mode)return;
    CacheScrollDraft();
    ChoiceSource=Source;ChoiceRewardId=Source==ERogueChoiceSource::PowerScroll?RewardId:NAME_None;
    // A scroll can be dismissed and revisited in any order. Its paid reservation
    // lifetime follows committed acquisitions, never the age of a cached draft.
    // Level choices are mandatory and retain their existing generation clock.
    ChoiceGeneration=Source==ERogueChoiceSource::PowerScroll?
        SourceGenerations[int32(Source)]:++SourceGenerations[int32(Source)];
    LockedOffers.RemoveAll([this](const FLockedBlessingOffer& Offer)
    {
        if(Offer.Source!=ChoiceSource)return false;
        const int32 Index=FindPower(Offer.PowerId);
        return Offer.LastGeneration<ChoiceGeneration || !IsEligibleForChoice(Index,ChoiceSource) ||
            GetNextRank(Index)!=Offer.Rank || !HasMeaningfulUpgrade(Index,Offer.Rarity);
    });
    if(const auto* Draft=ScrollChoiceDrafts.Find(ChoiceRewardId);Source==ERogueChoiceSource::PowerScroll&&Draft)
    {
        Mode->BoonChoices=Draft->Choices;Mode->BoonChoiceRarities=Draft->Rarities;
        TSet<int32> Valid;
        for(int32 Slot=0;Slot<Mode->BoonChoices.Num();)
        {
            if(Mode->BoonChoiceRarities.IsValidIndex(Slot)&&IsEligibleForChoice(Mode->BoonChoices[Slot],Source)&&
                HasMeaningfulUpgrade(Mode->BoonChoices[Slot],Mode->BoonChoiceRarities[Slot])&&!Valid.Contains(Mode->BoonChoices[Slot]))
            {Valid.Add(Mode->BoonChoices[Slot]);++Slot;}
            else
            {
                Mode->BoonChoices.RemoveAt(Slot);
                if(Mode->BoonChoiceRarities.IsValidIndex(Slot))Mode->BoonChoiceRarities.RemoveAt(Slot);
            }
        }
        const bool bNeedsReplacement=Valid.Num()!=Draft->Choices.Num()||Valid.IsEmpty();
        TSet<int32> Reserved;
        for(const auto& Offer:LockedOffers)if(Offer.Source==ChoiceSource)Reserved.Add(FindPower(Offer.PowerId));
        for(const auto& Offer:LockedOffers)if(Offer.Source==ChoiceSource)
        {
            const int32 Index=FindPower(Offer.PowerId);
            int32 Slot=Mode->BoonChoices.IndexOfByKey(Index);
            if(Slot==INDEX_NONE&&Mode->BoonChoices.Num()<3)
            {Slot=Mode->BoonChoices.Add(Index);Mode->BoonChoiceRarities.Add(Offer.Rarity);}
            if(Slot==INDEX_NONE)
                for(int32 Candidate=Mode->BoonChoices.Num()-1;Candidate>=0;--Candidate)
                    if(!Reserved.Contains(Mode->BoonChoices[Candidate]))
                    {Slot=Candidate;Mode->BoonChoices[Slot]=Index;break;}
            if(Slot!=INDEX_NONE)Mode->BoonChoiceRarities[Slot]=Offer.Rarity;
        }
        // Reconcile exact reservations without rerolling unaffected cached cards.
        // Randomness is needed only when an invalidated offer leaves a vacancy.
        if(bNeedsReplacement&&Mode->BoonChoices.Num()<3)
        {
            Valid.Reset();for(int32 Index:Mode->BoonChoices)Valid.Add(Index);
            GenerateChoiceSet(Valid,false);
        }
        CacheScrollDraft();
        if(Mode->RunReport)Mode->RunReport->RecordChoiceOffers(Source==ERogueChoiceSource::PowerScroll?TEXT("power_scroll"):TEXT("level_up"),ChoiceRewardId,ChoiceGeneration);
        return;
    }
    // Carry exact offers from the preceding choice, even though AcquireChoice cleared the cards.
    Mode->BoonChoices.Reset(); Mode->BoonChoiceRarities.Reset();
    for(const auto& Offer:LockedOffers)if(Offer.Source==ChoiceSource)
    { Mode->BoonChoices.Add(FindPower(Offer.PowerId)); Mode->BoonChoiceRarities.Add(Offer.Rarity); }
    GenerateChoiceSet({},false);
    CacheScrollDraft();
    if(Mode->RunReport)Mode->RunReport->RecordChoiceOffers(Source==ERogueChoiceSource::PowerScroll?TEXT("power_scroll"):TEXT("level_up"),ChoiceRewardId,ChoiceGeneration);
}

void URogueDivinity::GenerateChoiceSet(const TSet<int32>& PreservedPowers,bool bPreferDifferent)
{
    if(!Mode)return;
    const auto PreviousChoices=Mode->BoonChoices;
    const auto PreviousRarities=Mode->BoonChoiceRarities;
    TArray<int32> Kept; TArray<ERogueRarity> KeptRarities;
    for(int32 Slot=0;Slot<PreviousChoices.Num();++Slot)
        if(PreviousRarities.IsValidIndex(Slot) && IsEligibleForChoice(PreviousChoices[Slot],ChoiceSource) &&
            HasMeaningfulUpgrade(PreviousChoices[Slot],PreviousRarities[Slot]) &&
            (PreservedPowers.Contains(PreviousChoices[Slot]) || IsChoiceLocked(Slot)))
        { Kept.Add(PreviousChoices[Slot]); KeptRarities.Add(PreviousRarities[Slot]); }
    Mode->BoonChoices.Reset();Mode->BoonChoiceRarities.Reset();
    Mode->BoonChoices=MoveTemp(Kept); Mode->BoonChoiceRarities=MoveTemp(KeptRarities);
    if(Mode->BoonRarities.Num()!=GetDefinitions().Num())Mode->BoonRarities.Init(ERogueRarity::Common,GetDefinitions().Num());
    struct FCandidate {int32 Index;ERogueRarity Quality;int Weight;};TArray<FCandidate> Pool;
    const FName Hero=Mode->Progression?Mode->Progression->GetActiveCharacterId():NAME_None;
    for(int I=0;I<GetDefinitions().Num();++I)
    {
        if(!IsEligibleForChoice(I,ChoiceSource)||Mode->BoonChoices.Contains(I))continue;
        const auto& D=GetDefinitions()[I]; const int R=Mode->RunRandom.RandRange(0,999);
        ERogueRarity Q=R<600?ERogueRarity::Common:R<870?ERogueRarity::Magic:R<970?ERogueRarity::Rare:R<995?ERogueRarity::Unique:ERogueRarity::Legendary;
        if(D.bLegendaryOnly) {if(Mode->RunRandom.FRand()>.10f)continue;Q=ERogueRarity::Legendary;}
        const ERogueRarity OwnedQ=Mode->BoonRarities[I];
        Q=static_cast<ERogueRarity>(FMath::Max(int(Q),int(OwnedQ)));
        if(RoguePowerEvolution::Find(D.Id))Q=ERogueRarity::Common;
        if(!HasMeaningfulUpgrade(I,Q))continue;
        int Weight=Mode->BoonRank(I)>0?8:3;
        const auto Category=GetCategory(D.Id);
        if(Category==ERoguePowerCategory::WeaponUpgrade)Weight+=2;
        if(Category==ERoguePowerCategory::PowerUpgrade)Weight+=3;
        // Distant autonomous strikes are occasional commitments; close control,
        // ground effects and the owned build receive more opportunities to grow.
        if(Mode->BoonRank(I)==0&&(D.Id==TEXT("Thunderbolt")||D.Id==TEXT("TidalWave")||D.Id==TEXT("DivineReprisal")||D.Id==TEXT("WildHunt")))Weight=1;
        if(D.bLegendaryOnly) Weight=4;
        if(Hero==TEXT("Hecate") && I>=36 && I<=38 && Mode->BoonRank(I)==0)Weight=7;
        if(Hero==TEXT("Atalanta") && (I==31||I==32))Weight=8;
        if((Hero==TEXT("FallenHoplite") || Hero==TEXT("StyxWolf")) && (I==6||I==8||I==10||I==13||I==33)) Weight+=4;
        if((Hero==TEXT("FallenHoplite") || Hero==TEXT("StyxWolf")) && D.Id==TEXT("TitansReach"))Weight+=4;
        if(Hero==TEXT("StyxWolf") && D.Id==TEXT("AlphaPack") && Mode->BoonRank(I)==0)Weight+=3;
        // Keep two open choices while making established schools and their support easier to develop.
        int32 SchoolOwned=0;
        for(int32 J=0;J<GetDefinitions().Num();++J)
            if(GetDefinitions()[J].SchoolIndex==D.SchoolIndex && Mode->BoonRank(J)>0) ++SchoolOwned;
        if(!D.bLegendaryOnly) Weight+=FMath::Min(6,SchoolOwned*2);
        if(D.Prerequisite>=0 && Mode->BoonRank(D.Prerequisite)>0) Weight+=3;
        Pool.Add({I,Q,Weight});
    }
    // A random rarity/legendary gate must never strand an otherwise eligible final choice.
    if(Pool.IsEmpty() && Mode->BoonChoices.IsEmpty())
        for(int32 I=0;I<GetDefinitions().Num();++I)
        {
            if(!IsEligibleForChoice(I,ChoiceSource))continue;
            const auto& D=GetDefinitions()[I];
            const int32 First=RoguePowerEvolution::Find(D.Id)?0:int(GetRarity(D.Id));
            for(int32 Q=First;Q<=int(ERogueRarity::Legendary);++Q)
                if(HasMeaningfulUpgrade(I,static_cast<ERogueRarity>(Q)))
                {Pool.Add({I,static_cast<ERogueRarity>(Q),1});break;}
        }
    if(bPreferDifferent)
    {
        const int32 Needed=3-Mode->BoonChoices.Num();
        const int32 Alternatives=Pool.FilterByPredicate([&](const FCandidate& C){return !PreviousChoices.Contains(C.Index);}).Num();
        if(Alternatives>=Needed) Pool.RemoveAll([&](const FCandidate& C){return PreviousChoices.Contains(C.Index);});
    }
    // Level foundations remain passives. Hecate's first scroll offers a summon.
    // It is a choice, never an automatic power grant; rejecting it keeps the other cards available.
    TArray<FName> Foundations;
    if(ChoiceSource==ERogueChoiceSource::LevelUp&&(Hero==TEXT("FallenHoplite") || Hero==TEXT("StyxWolf"))) Foundations={TEXT("Rend")};
    else if(ChoiceSource==ERogueChoiceSource::LevelUp&&Hero==TEXT("Atalanta")) Foundations={TEXT("Ricochet")};
    else if(ChoiceSource==ERogueChoiceSource::PowerScroll&&Hero==TEXT("Hecate")) Foundations={TEXT("AsphodelLegion"),TEXT("ShadesOfStyx")};
    bool bHasFoundation=false;
    for(FName Id:Foundations) bHasFoundation|=GetRank(Id)>0;
    const bool bFoundationWindow=ChoiceSource==ERogueChoiceSource::PowerScroll?GetAcquiredPowerCount()==0:Mode->Level<=4;
    if(bFoundationWindow && !bHasFoundation && !bPreferDifferent && Mode->BoonChoices.Num()<3)
    {
        TArray<int32> Available;
        for(int32 J=0;J<Pool.Num();++J) if(Foundations.Contains(GetDefinitions()[Pool[J].Index].Id)) Available.Add(J);
        if(!Available.IsEmpty())
        {
            const int32 Chosen=Available[Mode->RunRandom.RandHelper(Available.Num())];
            Mode->BoonChoices.Add(Pool[Chosen].Index);Mode->BoonChoiceRarities.Add(Pool[Chosen].Quality);Pool.RemoveAtSwap(Chosen);
        }
    }
    while(Pool.Num() && Mode->BoonChoices.Num()<3)
    {
        TArray<int32> Candidates;
        // Pick a build category before picking its entries. Adding many upgrade
        // variants no longer floods the draft or makes weapon growth dominant.
        // With no acquired power: 45% weapon / 55% passive. Once powers are
        // owned: 50% owned power / 30% passive / 20% weapon; with three powers,
        // 60% power / 30% passive / 10% weapon. Renormalize over
        // categories that have legal candidates. Scroll acquisition is unchanged.
        if(ChoiceSource==ERogueChoiceSource::LevelUp)
        {
            const auto GroupOf=[&](int32 Index)
            {
                const FName Id=GetDefinitions()[Index].Id,Parent=GetPowerParent(Id);
                const auto Category=GetCategory(Id);
                if(Category==ERoguePowerCategory::WeaponUpgrade)return 0;
                return Category==ERoguePowerCategory::Passive||Parent==TEXT("GlacialTrail")?1:2;
            };
            TArray<int32> Groups[3];
            for(int32 J=0;J<Pool.Num();++J)Groups[GroupOf(Pool[J].Index)].Add(J);
            const int32 PowerCount=GetAcquiredPowerCount();const bool bHasPowers=PowerCount>0;
            const int32 Weights[]={PowerCount>=3?10:bHasPowers?20:45,bHasPowers?30:55,PowerCount>=3?60:bHasPowers?50:0};
            int32 GroupTotal=0;for(int32 G=0;G<3;++G)if(!Groups[G].IsEmpty())GroupTotal+=Weights[G];
            if(GroupTotal>0)
            {
                int32 PickGroup=Mode->RunRandom.RandHelper(GroupTotal),ChosenGroup=1;
                for(int32 G=0;G<3;++G)if(!Groups[G].IsEmpty())
                {PickGroup-=Weights[G];if(PickGroup<0){ChosenGroup=G;break;}}
                Candidates=Groups[ChosenGroup];
                if(ChosenGroup==2)
                {
                    // Each acquired power gets the same chance to develop even
                    // when one has more named or mastery upgrades than another.
                    TArray<FName> Parents;
                    const auto ParentOf=[&](int32 J){const FName Id=GetDefinitions()[Pool[J].Index].Id,Parent=GetPowerParent(Id);return Parent.IsNone()?Id:Parent;};
                    for(int32 J:Candidates)Parents.AddUnique(ParentOf(J));
                    const FName Selected=Parents[Mode->RunRandom.RandHelper(Parents.Num())];
                    Candidates.RemoveAll([&](int32 J){return ParentOf(J)!=Selected;});
                }
            }
        }
        if(Candidates.IsEmpty())for(int32 J=0;J<Pool.Num();++J)Candidates.Add(J);
        int Total=0;for(int32 J:Candidates)Total+=Pool[J].Weight;
        int Pick=Mode->RunRandom.RandHelper(Total),Chosen=Pool.Num()-1;
        for(int32 J:Candidates){Pick-=Pool[J].Weight;if(Pick<0){Chosen=J;break;}}
        Mode->BoonChoices.Add(Pool[Chosen].Index);Mode->BoonChoiceRarities.Add(Pool[Chosen].Quality);Pool.RemoveAtSwap(Chosen);
    }
}
bool URogueDivinity::AcquireChoice(int32 Slot)
{
    if(!Mode||Mode->bRunOverviewOpen||Mode->Phase!=ERoguePhase::ChoosingBoon||!Mode->BoonChoices.IsValidIndex(Slot)||!Mode->BoonChoiceRarities.IsValidIndex(Slot))return false;
    const int I=Mode->BoonChoices[Slot]; if(!IsEligibleForChoice(I,ChoiceSource)||!Mode->BoonRanks.IsValidIndex(I)||!Mode->BoonRarities.IsValidIndex(I))return false;
    const auto& D=GetDefinitions()[I];
    const ERogueRarity NewQ=Mode->BoonChoiceRarities[Slot];
    if(RoguePowerEvolution::Find(D.Id)&&NewQ!=ERogueRarity::Common)return false;
    if(int(NewQ)>int(ERogueRarity::Legendary))return false;
    if(D.bLegendaryOnly&&NewQ!=ERogueRarity::Legendary)return false;
    if(!HasMeaningfulUpgrade(I,NewQ))return false;
    const int32 NextRank=GetNextRank(I);
    const int32 OldRank=Mode->BoonRanks[I];
    const ERogueRarity OldQuality=Mode->BoonRarities[I];
    const ERogueRarity NextQuality=D.bRepeatable?ERogueRarity::Common:static_cast<ERogueRarity>(FMath::Max(int(NewQ),int(Mode->BoonRarities[I])));
    const FName TimingParent=ResolveCadenceParent(D.Id);
    const float PreviousPeriod=GetPowerCadenceSeconds(TimingParent);
    const float ProposedPeriod=GetPowerCadenceSeconds(TimingParent,D.Id,NextRank,NextQuality);
    const float PreviousSoulPeriod=TimingParent==TEXT("SoulHarvest")?
        10.f*GetPowerTempoMultiplier(TimingParent)/(1.f+.08f*GetValue(TimingParent)):0.f;
    if(D.Id==TEXT("SilverVolley")) RecordSilverVolleyAcquisition(Mode->BoonRanks[I],Mode->BoonRarities[I],NextRank,NextQuality);
    RecordPowerCadenceImprovement(D.Id,NextRank,NextQuality);
    Mode->BoonRanks[I]=NextRank;
    Mode->BoonRarities[I]=NextQuality;
    if(PreviousPeriod>0.f&&ProposedPeriod>0.f&&ProposedPeriod<PreviousPeriod)
    {
        // Keep the earned fraction of the pending attack; the new cadence takes
        // effect immediately when the choice menu closes. No elapsed game time
        // or protected healing/reformation clock is advanced by the purchase.
        const float Ratio=ProposedPeriod/PreviousPeriod;
        AscensionRuntime.RescaleCadence(TimingParent,Ratio);
        if(float* Remaining=Timers.Find(TimingParent);Remaining&&*Remaining>0.f)*Remaining*=Ratio;
        if(TimingParent==TEXT("BirdSwarm"))BirdAccumulator*=Ratio;
        if(TimingParent==TEXT("CinderTrail")&&CinderTickRemaining>0.f)CinderTickRemaining*=Ratio;
        if(PreviousSoulPeriod>0.f)
            if(float* Remaining=Timers.Find(TEXT("PassiveSoul"));Remaining&&*Remaining>0.f)
                *Remaining*=10.f*GetPowerTempoMultiplier(TimingParent)/(1.f+.08f*GetValue(TimingParent))/PreviousSoulPeriod;
    }
    RecordEvolutionImprovement(D.Id,OldRank);
    if(Mode->RunReport)
    {
        const FName Parent=GetCategory(D.Id)==ERoguePowerCategory::Power?D.Id:GetPowerParent(D.Id);
        if(GetCategory(Parent)==ERoguePowerCategory::Power)
            Mode->RunReport->RecordPowerPurchase(Parent,D.Id==Parent&&OldRank==0,Mode->RunTime);
        Mode->RunReport->RecordUpgrade(D.Id,Parent,OldRank,NextRank,OldQuality,NextQuality,
            ChoiceSource==ERogueChoiceSource::PowerScroll?TEXT("power_scroll"):TEXT("level_up"),ChoiceRewardId,Slot);
    }
    LockedOffers.RemoveAll([&](const FLockedBlessingOffer& Offer){return Offer.PowerId==D.Id || (Offer.Source==ChoiceSource&&Offer.LastGeneration<=ChoiceGeneration);});
    if(ChoiceSource==ERogueChoiceSource::PowerScroll)
    {
        ++SourceGenerations[int32(ChoiceSource)];
        if(!ChoiceRewardId.IsNone())ScrollChoiceDrafts.Remove(ChoiceRewardId);
    }
    Mode->BoonChoices.Reset();Mode->BoonChoiceRarities.Reset();
    ChoiceSource=ERogueChoiceSource::LevelUp;ChoiceRewardId=NAME_None;ChoiceGeneration=SourceGenerations[0];
    return true;
}
FString URogueDivinity::DescribeAt(int32 I,int32 Rank,ERogueRarity Q) const
{
    if(!GetDefinitions().IsValidIndex(I))return FString();
    if(Rank<=0)return TEXT("Not acquired");
    const FName PowerId=GetDefinitions()[I].Id;
    const FString Reference=[&]() -> FString
    {
    const float PowerDamage=GetPowerDamageMultiplier(PowerId),PowerArea=GetPowerAreaMultiplier(PowerId),PowerTempo=GetPowerTempoMultiplierAt(PowerId,PowerId,Rank,Q);
    const float TypeBonus=Mode&&Mode->Hero?Mode->Hero->Stats.DamageTypeBonuses.Get(RogueDamage::TypeForSource(URogueRunReport::PowerSource(PowerId))):0.f;
    const float V=Rank*QualityMultiplier(Q); const float S=DamageScale()*PowerDamage*(1.f+TypeBonus);
    const float A=(Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f)*PowerArea;
    const bool bMelee=Mode && Mode->Hero && Mode->Hero->IsMeleeWeapon();
    if(I>=61)return DescribeMasteryAt(GetDefinitions()[I].Id,Rank,Q);
    auto Period=[&](float T){return GetPowerInterval(PowerId,T,PowerId,Rank,Q);};
    auto Pct=[](float F){return F*100.f;};
    switch(I)
    {
    case 0:return FString::Printf(TEXT("%.0f damage every %s; up to %d targets at full damage; %.0f targeting range"),GetPowerBaseDamageAt(PowerId,Rank,Q,(30.f+20.f*Rank)/50.f)*S*(1+.2f*GetValue(TEXT("HighVoltage")))*(1.f+.15f*GetValue(TEXT("Stormchain"))),*RogueNumberFormatting::Seconds(Period(3)),1+2*GetRank(TEXT("Stormchain")),1000.f*PowerArea*(1.f+GetPowerUpgradeValue(PowerId,TEXT("Range"))));
    case 1:return FString::Printf(TEXT("Lightning jumps +%d at full damage; Thunderbolt damage +%.0f%%"),2*Rank,15*V);
    case 2:return FString::Printf(TEXT("A traveling storm core every %s; %.0f lightning damage per pulse in %.0f radius. 25%% slow for 3s. Electrified: +15%% lightning damage taken for 3s."),*RogueNumberFormatting::Seconds(Period(4)),GetPowerBaseDamageAt(PowerId,Rank,Q,(14.f+12.f*Rank)/26.f)*S,210*A);
    case 3:return FString::Printf(TEXT("%.0f%% of the critical hit's damage to one other enemy; %s cooldown"),25*V*PowerDamage,*RogueNumberFormatting::Seconds(.6f*PowerTempo));
    case 4:return FString::Printf(TEXT("+%.0f%% Thunderbolt damage; +%.0f jump distance"),20*V,30*V);
    case 5:return FString::Printf(TEXT("%.0f damage per strike to up to 8 enemies every %s; %.0f targeting range"),GetPowerBaseDamageAt(PowerId,Rank,Q)*S,*RogueNumberFormatting::Seconds(Period(6)),1100.f*PowerArea*(1.f+GetPowerUpgradeValue(PowerId,TEXT("Range"))));
    case 6:return FString::Printf(TEXT("%.0f bleed damage/sec for 3s"),3.6f*S*V);
    case 7:return FString::Printf(TEXT("%.0f damage every %s; %.0f bleed/sec for 3s; %.0f radius"),(18+18*V)*S,*RogueNumberFormatting::Seconds(Period(5)),4*V*S,240*A);
    case 8:return FString::Printf(TEXT("+%.0f%% basic attack damage against enemies below 35%% health"),15*V);
    case 9:return FString::Printf(TEXT("Bleeding kills restore +%.1f Life; 8s healing cooldown"),RogueHealingBalance::Discrete(.1f*V));
    case 10:return FString::Printf(TEXT("+%.0f%% attack speed and +%.0f%% basic attack damage for 4s, every %s"),12*V,8*V,*RogueNumberFormatting::Seconds(Period(9)));
    case 11:return FString::Printf(TEXT("%.0f damage; %.0f radius; %s cooldown"),35*S,180*A,*RogueNumberFormatting::Seconds(.3f*PowerTempo));
    case 12:return FString::Printf(TEXT("%.0f damage every %s; %.0f%% slow for 3s; %.0f radius"),(18+13*V)*S*.85f,*RogueNumberFormatting::Seconds(Period(4.5f)),100*(.3f+.05f*GetValue(TEXT("DeepFreeze"))),(260+30*GetValue(TEXT("DeepFreeze")))*A);
    case 13:return FString::Printf(TEXT("Basic hits slow enemies by %.0f%% for 2s"),Pct(FMath::Min(.65f,.10f+.07f*V)));
    case 14:return FString::Printf(TEXT("%.0f frost damage per dodge; 50%% slow for 3s"),20*V*S);
    case 15:return FString::Printf(TEXT("+%.0f Frost Nova radius; slow increases from 30%% to %.0f%%"),30*V,30+5*V);
    case 16:return FString::Printf(TEXT("Block one entire hit after %.2fs without being hit. Any hit restarts the cooldown."),FMath::Max(6.f,8.f-.25f*V));
    case 17:return FString::Printf(TEXT("Gather orbiting ice every %s and release it when you stop or it is fully charged. %.0f damage across the hail release; 75%% slow for 3s."),*RogueNumberFormatting::Seconds(Period(7)),GetPowerBaseDamageAt(PowerId,Rank,Q)*S);
    case 18:return FString::Printf(TEXT("A traveling crest every %s deals %.0f damage once per enemy; %.0f impact radius; 25%% slow for 3s."),*RogueNumberFormatting::Seconds(Period(4)),GetPowerBaseDamageAt(PowerId,Rank,Q,(18.f+18.f*Rank)/36.f)*S,170*A);
    case 19:return FString::Printf(TEXT("%.0f damage every %s; %.0f radius; knock back %.0f distance; 35%% slow for 3s"),12*V*S*.85f,*RogueNumberFormatting::Seconds(Period(5)),440*A,
        HasEvolution(TEXT("Undertow"),TEXT("RiptideWell"))?FMath::Min(150.f,30*V+60.f):FMath::Min(110.f,30*V));
    case 20:return FString::Printf(TEXT("Restore +%.1f Life every 20s while injured; power cooldown bonuses do not affect this interval"),RogueHealingBalance::Discrete(.1f*V));
    case 21:return FString::Printf(TEXT("%.0f%% damage reduction for 2s after dodge"),8*V);
    case 22:return FString::Printf(TEXT("Basic attacks build piercing lances: %.0f first-hit damage. Lance reach +%.0f%%; 20%% slow for 3s. Average release every %s at current weapon speed."),GetPowerBaseDamageAt(PowerId,Rank,Q,float(Rank))*S,100.f*GetPowerUpgradeValue(PowerId,TEXT("Range")),*RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(PowerId,PowerId,Rank,Q)));
    case 23:return FString::Printf(TEXT("Rain salvo every %s; %.0f damage per landing; 60%% slow for 3s. Restore +0.3 Life when cast (12s healing cooldown)."),*RogueNumberFormatting::Seconds(Period(8)),GetPowerBaseDamageAt(PowerId,Rank,Q)*S);
    case 24:return FString::Printf(TEXT("Take %.0f%% less damage; maximum 65%% reduction from powers"),4*V);
    case 25:return FString::Printf(TEXT("%.0f damage; %.0f radius; %s cooldown"),22*V*S,180*A,*RogueNumberFormatting::Seconds(PowerTempo));
    case 26:return FString::Printf(TEXT("%.0f total damage shared among enemies in each pulse, every %s. Restore +%.1f Life on a pulse (12s healing cooldown)."),GetPowerBaseDamageAt(PowerId,Rank,Q,float(Rank))*S,*RogueNumberFormatting::Seconds(Period(6)),RogueHealingBalance::Discrete(.1f*V,.3f));
    case 27:return FString::Printf(TEXT("+%.0f maximum health; take %.0f%% less damage below half health"),12*V,3.5f*V);
    case 28:return FString::Printf(TEXT("Basic attacks build releases of 2 sacred bolts; %.0f damage per bolt across its flight and lingering contact. Average release every %s at current weapon speed."),GetPowerBaseDamageAt(PowerId,Rank,Q,float(Rank))*S,*RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(PowerId,PowerId,Rank,Q)));
    case 29:return FString::Printf(TEXT("Restore +0.5 Life (40s healing cooldown) and deal %.0f damage below %d%% Life; %s burst cooldown"),80*S,GetRank(RoguePowerEvolution::MakeId(TEXT("UnbrokenOath"),TEXT("EarlyOath")))>0?45:35,*RogueNumberFormatting::Seconds(Period(30)));
    case 30:return FString::Printf(TEXT("Marked targets take +%.0f%% damage for 4s"),100*FMath::Min(.6f,.1f+.04f*V));
    case 31:
        if(bMelee&&Mode->Hero->GetActiveWeapon()==ERogueWeapon::Spear)
            return FString::Printf(TEXT("Every third basic attack throws a spear: +%d jumps; damage kept per jump +%.0f%%, up to 80%%. Extra spears share these jumps."),Rank,5.f+1.5f*V);
        return bMelee?FString::Printf(TEXT("Attack speed +%d%%; basic attack damage +%.0f%%"),6*Rank,1.5f*V):FString::Printf(TEXT("Chain jumps +%d; damage kept per chain +%.0f%%, up to 80%%"),Rank,5.f+1.5f*V);
    case 32:return bMelee?FString::Printf(TEXT("+%.0f%% basic attack range; +%.0f%% basic attack damage"),5*V,2.5f*V):FString::Printf(TEXT("+%.0f%% basic attack range; +%.0f%% projectile speed; +%.0f jump distance; +%.0f%% damage kept per jump, up to %d%%"),5*V,10*V,45*V,2.5f*V,GetRank(TEXT("Ricochet"))>0?80:75);
    case 33:
    {
        const float SecondaryDamage=100.f*RogueWeaponBalance::SecondaryDamage(V);
        return FString::Printf(TEXT("Basic attacks Echo once at %.0f%% damage. Echoes cannot Echo or trigger basic-attack effects."),SecondaryDamage);
    }
    case 34:return FString::Printf(TEXT("+%.0f%% critical hit chance; +%.0f%% critical hit damage"),3*V,10*V);
    case 35:return FString::Printf(TEXT("Basic attacks build volleys of 5 individually aimed arrows; %.0f damage each; 2 jumps, each keeping 75%% damage. Average volley every %s at current weapon speed."),GetPowerBaseDamageAt(PowerId,Rank,Q)*S,*RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(PowerId,PowerId,Rank,Q)));
    case 36:case 37:case 38:case 39:case 44:case 45:
    {
        const float B=10.f+(Mode?Mode->Level:1)*.45f;
        const float DM=Mode&&Mode->Hero?Mode->Hero->Stats.SummonDamageMultiplier:1.f;
        const float Life=Mode&&Mode->Hero?Mode->Hero->Stats.SummonDurationMultiplier:1.f;
        const float HP=Mode&&Mode->Hero?Mode->Hero->Stats.SummonHealthMultiplier:1.f;
        const float SummonTypeBonus=Mode&&Mode->Hero?Mode->Hero->Stats.DamageTypeBonuses.Get(I==37||I==45?ERogueDamageType::Magic:ERogueDamageType::Physical):0.f;
        int Count=I==39?1:I>=44?6:I==38?Rank:1+Rank;
        float D=I==36?1+.2f*V:I==37?.8f+.15f*V:I==38?1+.2f*V:I==39?1.8f+.4f*V:I==44?1.7f:1.4f;
        if((I==37||I==45)&&(I==45||GetRank(TEXT("ProcessionOfStyx"))))D*=1.15f;
        const float Dur=I==36?28:I==37?22:I==38?26:I==39?32:I==44?40:35;
        const float Health=I==36?55:I==37?36:I==38?38:I==39?100+18*V:I==44?85:50;
        const float SummonPowerDamage=GetSummonPowerDamageMultiplier(PowerId);
        FString Result=FString::Printf(TEXT("Summons: %d; %.0f damage every %s; %.0f health; %.0fs lifetime. Fallen maintained summons reform after about 4s."),Count,B*D*DM*SummonPowerDamage*(1.f+SummonTypeBonus),*RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(PowerId,PowerId,Rank,Q)),Health*HP*PowerArea,Dur*Life*PowerArea);
        if(I==37||I==45)Result+=TEXT(" Curse: +10% summon damage taken for 3s.");
        if(I==45)Result+=TEXT(" +15% damage for all ghosts.");
        return Result;
    }
    case 40:return FString::Printf(TEXT("+%.0f%% summon damage; +%.0f%% summon attack speed; maintain %d Bound Shade%s"),10*V,3*V,Rank,Rank==1?TEXT(""):TEXT("s"));
    case 41:return FString::Printf(TEXT("1 soul per 6 kills and every %s; store up to %d souls. Spend %d souls to summon %d ghost%s for %.0fs, at most once every %s. Ghost attacks every %s; recruitment is separate from attack speed"),*RogueNumberFormatting::Seconds(10.f*PowerTempo/(1.f+.08f*V)),RogueSoulHarvest::StoredSoulLimit,RogueSoulHarvest::SoulsPerGroup,Rank,Rank==1?TEXT(""):TEXT("s"),10.f*PowerArea*(Mode&&Mode->Hero?Mode->Hero->Stats.SummonDurationMultiplier:1.f),*RogueNumberFormatting::Seconds(RogueSoulHarvest::GroupRecruitmentInterval),*RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(PowerId,PowerId,Rank,Q)));
    case 42:return FString::Printf(TEXT("+%.0f%% summon lifetime; +%.0f%% summon health"),25*V,20*V);
    case 43:return FString::Printf(TEXT("%.0f damage; %.0f radius; %s cooldown. Curse: +10%% summon damage taken and +20%% Funeral Rites damage taken for 4s"),14*V*(1+(Mode?Mode->Level:1)*.015f)*PowerDamage,160*A,*RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(PowerId,PowerId,Rank,Q)));
    case 46:return FString::Printf(TEXT("Movement speed +%s%%; diminishing returns above +20%%, sustained bonus limited to +50%%"),*RogueNumberFormatting::Whole(4*V));
    case 47:return FString::Printf(TEXT("+%s%% attack speed"),*RogueNumberFormatting::Whole(10*V));
    case 48:return FString::Printf(TEXT("Movement speed +%s%% and attack speed +%.0f%% for 1.5s after dodging. Temporary movement bonuses combine up to +20%%."),*RogueNumberFormatting::Whole(3*V),8*V);
    case 49:return FString::Printf(TEXT("Dodging restores +%.1f Life (shared 12s cooldown; combined maximum +0.5 Life); dodge recharge bonus +%s%%. Dodge recharge cannot fall below 3.5s."),RogueHealingBalance::Discrete(.1f*V),*RogueNumberFormatting::Whole(5*V));
    case 50:return FString::Printf(TEXT("+%.0f%% pickup range; +%.0f%% XP earned"),15*V,4*V);
    case 51:return FString::Printf(TEXT("30%% shorter power cooldowns. A rift every %s arms, then deals %.0f damage when it expires or %.0f when you touch it after arming; 70%% slow for 3s."),*RogueNumberFormatting::Seconds(Period(6)),GetPowerBaseDamageAt(PowerId,Rank,Q)*S,2.f*GetPowerBaseDamageAt(PowerId,Rank,Q)*S);
    case 52:return FString::Printf(TEXT("+%s%% basic attack range; wider melee strikes and larger basic-attack projectiles. Ordinary bonuses cap at 5x; named bonuses apply afterward."),*RogueNumberFormatting::Whole(20*V));
    case 53:
    {
        const FRogueStats Stats=Mode&&Mode->Hero?Mode->Hero->Stats:FRogueStats();
        const float Concord=GetRank(TEXT("WildConcord"))>0?1.25f:1.f;
        const int32 Desired=1+Rank+(GetRank(TEXT("WildConcord"))>0?1:0);
        return FString::Printf(TEXT("%d wolves; %.0f damage every %s; %.0f health; %.0fs lifetime. Fallen wolves reform after about 4s; wolf population is uncapped."),
            Desired,(10.f+.45f*(Mode?Mode->Level:1))*(1+.20f*V)*Stats.SummonDamageMultiplier*Concord*GetSummonPowerDamageMultiplier(PowerId)*(1.f+Stats.DamageTypeBonuses.Physical),
            *RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(PowerId,PowerId,Rank,Q)),(45+20*V)*Stats.SummonHealthMultiplier*PowerArea,24*Stats.SummonDurationMultiplier*PowerArea);
    }
    case 54:case 55:case 56:
    {
        const float Concord=GetRank(TEXT("WildConcord"))>0?1.25f:1.f;
        const float RadiusScale=A*(1+.15f*GetValue(TEXT("WildGrowth"))+(GetRank(TEXT("WildConcord"))>0?.15f:0.f));
        if(I==54)
        {
            const float Slow=100*FMath::Min(.65f,.25f+.05f*V);
            return FString::Printf(TEXT("Up to %d independently targeted vines, %.0f range; %.0f damage every %s. Pierce enemies along each path, once per enemy per cast. Slow: %.0f%% for 2s; elites %.0f%% for 1.2s; bosses %.0f%% for 0.6s."),2+Rank,(300+60*V)*RadiusScale,(16+14*V)*S*Concord,*RogueNumberFormatting::Seconds(Period(4)),Slow,Slow*.60f,Slow*.35f);
        }
        if(I==55)return FString::Printf(TEXT("%.0f radius; %.0f damage every %s"),(120+35*V)*RadiusScale,(4+4*V)*S*Concord,*RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(PowerId,PowerId,Rank,Q)));
        return FString::Printf(TEXT("%d persistent rocks; %.0f orbit radius; %.0f rock radius; %.0f earth damage per contact. Orbit clockwise at %.1f degrees/s. Each rock hits again on new contact, with no hit delay."),FMath::Min(7,2*Rank+(GetRank(TEXT("WildConcord"))>0?1:0)),(100+10*V)*RadiusScale,(18+2*V)*FMath::Sqrt(RadiusScale),GetPowerBaseDamageAt(PowerId,Rank,Q,(12.f+10.f*Rank)/22.f)*S*Concord,112.5f*(1+.20f*GetValue(TEXT("LivingStone")))*(1.f+GetPowerUpgradeValue(PowerId,TEXT("Speed")))/FMath::Max(UE_SMALL_NUMBER,PowerTempo));
    }
    case 57:return FString::Printf(TEXT("+%.0f%% range for Thornlash, Bird Swarm and Stone Ward"),15*V);
    case 58:return FString::Printf(TEXT("+%.0f%% summon damage; +%.0f%% summon attack speed"),8*V,4*V);
    case 59:return FString::Printf(TEXT("+%.0f%% Stone Ward orbit speed; +%.0f maximum health."),20*V,8*V);
    case 60:return TEXT("+25% Pan damage; +15% Pan range; +1 wolf and +1 rock for powers you own. Wolves remain fully additive.");
    }
    return FString();
    }();
    // These figures describe the unevolved component that upgrades strengthen.
    // They are not the transformed volley total or the damage of its new hits.
    return GetAscensionBranch(PowerId)>0?TEXT("Base power reference (before Evolution): ")+Reference:Reference;
}
FString URogueDivinity::DescribeEffect(int32 I) const
{
    if(!GetDefinitions().IsValidIndex(I)) return FString();
    if(const auto* Evolution=RoguePowerAscension::Find(GetAscensionId(GetDefinitions()[I].Id)))
        return Evolution->Description;
    FString Result=GetDefinitions()[I].Description;
    if(GetDefinitions()[I].Id==TEXT("PowerUpgrade.SacredGround.Force")&&GetAscensionBranch(TEXT("SacredGround"))>0)
        return TEXT("Increase Sacred Ground's base pulse damage, strengthening its evolved attacks.");
    if(GetDefinitions()[I].Id==TEXT("UnbrokenOath")&&GetRank(RoguePowerEvolution::MakeId(TEXT("UnbrokenOath"),TEXT("EarlyOath")))>0)
        Result.ReplaceInline(TEXT("35%"),TEXT("45%"));
    if(GetDefinitions()[I].Id==TEXT("SilverVolley"))
        return TEXT("Your basic attacks Echo once. Further ranks and rarity increase Echo damage.");
    if(Mode && Mode->Hero && Mode->Hero->IsMeleeWeapon())
    {
        if(I==31) Result=Mode->Hero->GetActiveWeapon()==ERogueWeapon::Spear?
            TEXT("Your thrown spear ricochets to additional enemies on every third basic attack."):
            TEXT("Basic attacks are faster and deal more damage.");
        else if(I==32) Result=TEXT("Basic attacks reach farther and deal more damage.");
        else Result.ReplaceInline(TEXT("volley"),TEXT("strike"));
    }
    return Result;
}
FString URogueDivinity::DescribePower(int32 I) const
{
    if(!Mode||!GetDefinitions().IsValidIndex(I))return FString();
    const auto& D=GetDefinitions()[I];
    if(RoguePowerEvolution::Find(D.Id))return DescribeMasteryAt(D.Id,Mode->BoonRank(I),GetRarity(D.Id));
    FString Text=DescribeEffect(I)+TEXT("\n")+DescribeAt(I,Mode->BoonRank(I),GetRarity(D.Id));
    const float T=GetCooldownRemaining(D.Id);if(T>0.f)Text+=FString::Printf(TEXT("\nReady in %.1fs"),T);
    return Text;
}
FString URogueDivinity::DescribeChoiceEffect(int32 Slot) const
{
    if(!Mode||!Mode->BoonChoices.IsValidIndex(Slot)||!Mode->BoonChoiceRarities.IsValidIndex(Slot))return FString();
    const int I=Mode->BoonChoices[Slot];const auto& D=GetDefinitions()[I];const int Rank=Mode->BoonRank(I);
    const auto Quality=D.bRepeatable?ERogueRarity::Common:static_cast<ERogueRarity>(FMath::Max(int(GetRarity(D.Id)),int(Mode->BoonChoiceRarities[Slot])));
    const auto WithCadence=[&](FString Result)
    {
        const FName Parent=GetPowerParent(D.Id),TimedPower=Parent.IsNone()?D.Id:Parent;
        const float Before=GetPowerCadenceSeconds(TimedPower),After=GetPowerCadenceSeconds(TimedPower,D.Id,GetNextRank(I),Quality);
        if(Before>0.f&&Before!=After)
            Result+=TEXT("\n\n")+GetPowerCadenceLabel(TimedPower)+TEXT(": ")+RogueNumberFormatting::SecondsComparison(Before,After);
        return Result;
    };
    if(const auto* Evolution=RoguePowerEvolution::Find(D.Id);Evolution&&!D.bRepeatable)
        return WithCadence(FString::Printf(TEXT("Learn %s.\n\nNow: %s\n\nNext: %s"),*Evolution->Name,Rank>0?TEXT("Learned"):TEXT("Not learned"),*DescribeMasteryAt(D.Id,1,ERogueRarity::Common)));
    if(D.bRepeatable)
        return WithCadence(DescribeEffect(I)+TEXT("\n\nNow: ")+DescribeMasteryAt(D.Id,Rank,ERogueRarity::Common)+
            TEXT("\n\nNext: ")+DescribeMasteryAt(D.Id,GetNextRank(I),ERogueRarity::Common));
    if(D.Id==TEXT("SilverVolley"))
    {
        const int32 NextRank=GetNextRank(I);
        const ERogueRarity NextQuality=static_cast<ERogueRarity>(FMath::Max(int(GetRarity(D.Id)),int(Mode->BoonChoiceRarities[Slot])));
        const float CurrentValue=Rank*QualityMultiplier(GetRarity(D.Id));
        const float NextValue=NextRank*QualityMultiplier(NextQuality);
        const FRogueStats* Stats=Mode->Hero?&Mode->Hero->Stats:nullptr;
        const bool bCurrentEcho=Stats&&(Stats->bBasicAttackEcho||Stats->MeleeEchoCount>0||Stats->ProjectileCount>1);
        const float CurrentDamage=100.f*(Stats?Stats->GetEchoDamageMultiplier():RogueWeaponBalance::SecondaryDamage(CurrentValue));
        const float NextDamage=CurrentDamage+100.f*(RogueWeaponBalance::SecondaryDamage(NextValue)-RogueWeaponBalance::SecondaryDamage(CurrentValue));
        const FString Now=bCurrentEcho?FString::Printf(TEXT("One basic-attack Echo at %.0f%% damage"),CurrentDamage):TEXT("No basic-attack Echo");
        return FString::Printf(TEXT("%s\n\nNow: %s\n\nNext: One basic-attack Echo at %.0f%% damage. Echoes never create another Echo."),
            bCurrentEcho?TEXT("Increase Echo damage."):TEXT("Your basic attacks now Echo once."),*Now,NextDamage);
    }
    return WithCadence(DescribeEffect(I)+TEXT("\n\nNow: ")+DescribeAt(I,Rank,GetRarity(D.Id))+TEXT("\n\nNext: ")+DescribeAt(I,GetNextRank(I),Quality));
}
