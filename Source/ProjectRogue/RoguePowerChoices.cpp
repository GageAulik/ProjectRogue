#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueHero.h"

bool URogueDivinity::IsEligible(int32 I) const
{
    const auto& Defs=GetDefinitions(); if(!Mode||!Defs.IsValidIndex(I))return false;
    const auto& D=Defs[I];
    if(BanishedPowers.Contains(D.Id))return false;
    if(D.Prerequisite>=0 && Mode->BoonRank(D.Prerequisite)<=0)return false;
    const bool bArmy=GetRank(TEXT("AsphodelLegion"))||GetRank(TEXT("ShadesOfStyx"))||GetRank(TEXT("OssuaryArchers"))||GetRank(TEXT("GraveCaptain"))||GetRank(TEXT("AlphaPack"));
    if((I==40 || I==42 || I==43 || D.Id==TEXT("PackBond"))&&!bArmy)return false;
    if(D.Id==TEXT("WildGrowth")&&!GetRank(TEXT("Thornlash"))&&!GetRank(TEXT("BirdSwarm"))&&!GetRank(TEXT("StoneWard")))return false;
    if(D.Id==TEXT("WildConcord"))
    {
        int32 Active=0;
        for(FName Id:{FName(TEXT("AlphaPack")),FName(TEXT("Thornlash")),FName(TEXT("BirdSwarm")),FName(TEXT("StoneWard"))}) Active+=GetRank(Id)>0?1:0;
        if(Active<2)return false;
    }
    if(D.bLegendaryOnly)
    {
        if(Mode->Level<10)return false;
        int Owned=0;for(int J=0;J<Defs.Num();++J)if(Defs[J].SchoolIndex==D.SchoolIndex&&Mode->BoonRank(J)>0)++Owned;
        if(Owned<2 || Mode->BoonRank(I)>=D.MaxRank)return false;
    }
    return Mode->BoonRank(I)<D.MaxRank || GetRarity(D.Id)!=ERogueRarity::Legendary;
}
void URogueDivinity::GenerateChoices()
{
    if(!Mode)return;
    ++ChoiceGeneration;
    LockedOffers.RemoveAll([this](const FLockedBlessingOffer& Offer)
    {
        const int32 Index=FindPower(Offer.PowerId);
        return Offer.LastGeneration<ChoiceGeneration || !IsEligible(Index) ||
            FMath::Min(Mode->BoonRank(Index)+1,GetDefinitions()[Index].MaxRank)!=Offer.Rank;
    });
    // Carry exact offers from the preceding choice, even though AcquireChoice cleared the cards.
    Mode->BoonChoices.Reset(); Mode->BoonChoiceRarities.Reset();
    for(const auto& Offer:LockedOffers)
    { Mode->BoonChoices.Add(FindPower(Offer.PowerId)); Mode->BoonChoiceRarities.Add(Offer.Rarity); }
    GenerateChoiceSet({},false);
}

void URogueDivinity::GenerateChoiceSet(const TSet<int32>& PreservedPowers,bool bPreferDifferent)
{
    if(!Mode)return;
    const auto PreviousChoices=Mode->BoonChoices;
    const auto PreviousRarities=Mode->BoonChoiceRarities;
    TArray<int32> Kept; TArray<ERogueRarity> KeptRarities;
    for(int32 Slot=0;Slot<PreviousChoices.Num();++Slot)
        if(PreviousRarities.IsValidIndex(Slot) && IsEligible(PreviousChoices[Slot]) &&
            (PreservedPowers.Contains(PreviousChoices[Slot]) || IsChoiceLocked(Slot)))
        { Kept.Add(PreviousChoices[Slot]); KeptRarities.Add(PreviousRarities[Slot]); }
    Mode->BoonChoices.Reset();Mode->BoonChoiceRarities.Reset();
    Mode->BoonChoices=MoveTemp(Kept); Mode->BoonChoiceRarities=MoveTemp(KeptRarities);
    if(Mode->BoonRarities.Num()!=GetDefinitions().Num())Mode->BoonRarities.Init(ERogueRarity::Common,GetDefinitions().Num());
    struct FCandidate {int32 Index;ERogueRarity Quality;int Weight;};TArray<FCandidate> Pool;
    const FName Hero=Mode->Progression?Mode->Progression->GetActiveCharacterId():NAME_None;
    for(int I=0;I<GetDefinitions().Num();++I)
    {
        if(!IsEligible(I)||Mode->BoonChoices.Contains(I))continue;
        const auto& D=GetDefinitions()[I]; const int R=Mode->RunRandom.RandRange(0,999);
        ERogueRarity Q=R<600?ERogueRarity::Common:R<870?ERogueRarity::Magic:R<970?ERogueRarity::Rare:R<995?ERogueRarity::Unique:ERogueRarity::Legendary;
        if(D.bLegendaryOnly) {if(Mode->RunRandom.FRand()>.10f)continue;Q=ERogueRarity::Legendary;}
        const ERogueRarity OwnedQ=Mode->BoonRarities[I];
        if(Mode->BoonRank(I)>=D.MaxRank && int(Q)<=int(OwnedQ))continue;
        Q=static_cast<ERogueRarity>(FMath::Max(int(Q),int(OwnedQ)));
        int Weight=Mode->BoonRank(I)>0?8:3;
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
            if(!IsEligible(I))continue;
            const auto& D=GetDefinitions()[I];
            const ERogueRarity Q=D.bLegendaryOnly?ERogueRarity::Legendary:
                Mode->BoonRank(I)>=D.MaxRank?static_cast<ERogueRarity>(FMath::Min(4,int(GetRarity(D.Id))+1)):GetRarity(D.Id);
            Pool.Add({I,Q,1});
        }
    if(bPreferDifferent)
    {
        const int32 Needed=3-Mode->BoonChoices.Num();
        const int32 Alternatives=Pool.FilterByPredicate([&](const FCandidate& C){return !PreviousChoices.Contains(C.Index);}).Num();
        if(Alternatives>=Needed) Pool.RemoveAll([&](const FCandidate& C){return PreviousChoices.Contains(C.Index);});
    }
    // During the first three level-ups, reserve one OFFER for a character foundation.
    // It is a choice, never an automatic power grant; rejecting it keeps the other cards available.
    TArray<FName> Foundations;
    if(Hero==TEXT("FallenHoplite") || Hero==TEXT("StyxWolf")) Foundations={TEXT("Rend")};
    else if(Hero==TEXT("Atalanta")) Foundations={TEXT("Ricochet")};
    else if(Hero==TEXT("Hecate")) Foundations={TEXT("AsphodelLegion"),TEXT("ShadesOfStyx")};
    bool bHasFoundation=false;
    for(FName Id:Foundations) bHasFoundation|=GetRank(Id)>0;
    if(Mode->Level<=4 && !bHasFoundation && !bPreferDifferent && Mode->BoonChoices.Num()<3)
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
        int Total=0;for(const auto& C:Pool)Total+=C.Weight;
        int Pick=Mode->RunRandom.RandHelper(Total),Chosen=Pool.Num()-1;
        for(int J=0;J<Pool.Num();++J){Pick-=Pool[J].Weight;if(Pick<0){Chosen=J;break;}}
        Mode->BoonChoices.Add(Pool[Chosen].Index);Mode->BoonChoiceRarities.Add(Pool[Chosen].Quality);Pool.RemoveAtSwap(Chosen);
    }
}
bool URogueDivinity::AcquireChoice(int32 Slot)
{
    if(!Mode||Mode->bRunOverviewOpen||Mode->Phase!=ERoguePhase::ChoosingBoon||!Mode->BoonChoices.IsValidIndex(Slot)||!Mode->BoonChoiceRarities.IsValidIndex(Slot))return false;
    const int I=Mode->BoonChoices[Slot]; if(!IsEligible(I)||!Mode->BoonRanks.IsValidIndex(I)||!Mode->BoonRarities.IsValidIndex(I))return false;
    const auto& D=GetDefinitions()[I];
    const ERogueRarity NewQ=Mode->BoonChoiceRarities[Slot];
    if(int(NewQ)>int(ERogueRarity::Legendary))return false;
    if(Mode->BoonRank(I)>=D.MaxRank && int(NewQ)<=int(Mode->BoonRarities[I]))return false;
    const int32 NextRank=FMath::Min(D.MaxRank,Mode->BoonRanks[I]+1);
    const ERogueRarity NextQuality=static_cast<ERogueRarity>(FMath::Max(int(NewQ),int(Mode->BoonRarities[I])));
    if(D.Id==TEXT("SilverVolley")) RecordSilverVolleyAcquisition(Mode->BoonRanks[I],Mode->BoonRarities[I],NextRank,NextQuality);
    Mode->BoonRanks[I]=NextRank;
    Mode->BoonRarities[I]=NextQuality;
    LockedOffers.RemoveAll([&](const FLockedBlessingOffer& Offer){return Offer.PowerId==D.Id || Offer.LastGeneration<=ChoiceGeneration;});
    Mode->BoonChoices.Reset();Mode->BoonChoiceRarities.Reset();
    return true;
}
FString URogueDivinity::DescribeAt(int32 I,int32 Rank,ERogueRarity Q) const
{
    if(!GetDefinitions().IsValidIndex(I))return FString();
    if(Rank<=0)return TEXT("Not acquired");
    const float V=Rank*QualityMultiplier(Q); const float S=DamageScale();
    const float CD=Mode&&Mode->Hero?Mode->Hero->Stats.CooldownMultiplier:1.f;
    const float A=Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f;
    const bool bMelee=Mode && Mode->Hero && Mode->Hero->IsMeleeWeapon();
    auto Period=[&](float T){return FMath::Max(.25f,T*CD);};
    auto Pct=[](float F){return F*100.f;};
    switch(I)
    {
    case 0:return FString::Printf(TEXT("%.0f damage every %.1fs; up to %d targets"),(30+20*V)*S*(1+.2f*GetValue(TEXT("HighVoltage"))),Period(3),1+GetRank(TEXT("Stormchain")));
    case 1:return FString::Printf(TEXT("Lightning jumps +%d; each keeps %.0f%% damage"),Rank,100*FMath::Min(.95f,.8f+.05f*QualityMultiplier(Q)));
    case 2:return FString::Printf(TEXT("%.0f damage every %.1fs; %.0f radius; 25%% slow for 3s"),(14+12*V)*S,Period(4),210*A);
    case 3:return FString::Printf(TEXT("%.0f%% of the critical hit's damage to one other enemy; 0.6s cooldown"),25*V);
    case 4:return FString::Printf(TEXT("+%.0f%% Thunderbolt damage; +%.0f jump distance"),20*V,30*V);
    case 5:return FString::Printf(TEXT("%.0f damage to each of up to 8 enemies every %.1fs"),110*S,Period(6));
    case 6:return FString::Printf(TEXT("%.1f bleed damage/sec for 3s"),3.6f*S*V);
    case 7:return FString::Printf(TEXT("%.0f damage every %.1fs; %.1f bleed/sec for 3s; %.0f radius"),(18+18*V)*S,Period(5),4*V*S,240*A);
    case 8:return FString::Printf(TEXT("+%.0f%% basic attack damage against enemies below 35%% health"),15*V);
    case 9:return FString::Printf(TEXT("Restore %.1f health per bleeding enemy killed; 1s cooldown"),ARogueHero::ScaleCombatHealing(1.5f*V));
    case 10:return FString::Printf(TEXT("+%.0f%% attack speed and +%.0f%% basic attack damage for 4s, every %.1fs"),12*V,8*V,Period(9));
    case 11:return FString::Printf(TEXT("%.0f damage; %.0f radius; 0.3s cooldown"),35*S,180*A);
    case 12:return FString::Printf(TEXT("%.0f damage every %.1fs; %.0f%% slow for 3s; %.0f radius"),(18+13*V)*S,Period(4.5f),100*(.3f+.05f*GetValue(TEXT("DeepFreeze"))),(260+30*GetValue(TEXT("DeepFreeze")))*A);
    case 13:return FString::Printf(TEXT("Basic hits slow enemies by %.0f%% for 2s"),Pct(FMath::Min(.65f,.10f+.07f*V)));
    case 14:return FString::Printf(TEXT("%.0f frost damage per dodge; 50%% slow for 3s"),20*V*S);
    case 15:return FString::Printf(TEXT("+%.0f Frost Nova radius; slow increases from 30%% to %.0f%%"),30*V,30+5*V);
    case 16:return FString::Printf(TEXT("Block one entire hit after %.2fs without being hit. Any hit restarts the cooldown."),FMath::Max(6.f,8.f-.25f*V));
    case 17:return FString::Printf(TEXT("%.0f damage every %.1fs; %.0f radius; 75%% slow for 3s"),95*S,Period(7),650*A);
    case 18:return FString::Printf(TEXT("%.0f damage every %.1fs; %.0f radius; 25%% slow for 3s"),(18+18*V)*S,Period(4),170*A);
    case 19:return FString::Printf(TEXT("%.0f damage every %.1fs; pull %.0f distance; 35%% slow for 3s"),12*V*S,Period(5),FMath::Min(110.f,30*V));
    case 20:return FString::Printf(TEXT("Restore %.1f health every %.1fs"),ARogueHero::ScaleCombatHealing(4*V),Period(8));
    case 21:return FString::Printf(TEXT("%.0f%% damage reduction for 2s after dodge"),8*V);
    case 22:return FString::Printf(TEXT("%.0f damage every fifth basic attack; %.0f radius; 20%% slow for 3s"),22*V*S,170*A);
    case 23:return FString::Printf(TEXT("%.0f damage every %.1fs; 60%% slow for 3s; restore %.1f health"),105*S,Period(8),ARogueHero::ScaleCombatHealing(10));
    case 24:return FString::Printf(TEXT("Take %.0f%% less damage; maximum 65%% reduction from powers"),4*V);
    case 25:return FString::Printf(TEXT("%.0f damage; %.0f radius; 1s cooldown"),22*V*S,180*A);
    case 26:return FString::Printf(TEXT("%.0f damage and %.1f health restored every %.1fs"),18*V*S,ARogueHero::ScaleCombatHealing(2*V),Period(6));
    case 27:return FString::Printf(TEXT("+%.0f maximum health; take %.0f%% less damage below half health"),12*V,3.5f*V);
    case 28:return FString::Printf(TEXT("2 bolts, %.0f damage each, every fourth basic attack"),20*V*S);
    case 29:return FString::Printf(TEXT("Restore %.1f%% maximum health and deal %.0f damage below 35%% health; %.1fs cooldown"),ARogueHero::ScaleCombatHealing(30),80*S,Period(30));
    case 30:return FString::Printf(TEXT("Marked targets take +%.0f%% damage for 4s"),100*FMath::Min(.6f,.1f+.04f*V));
    case 31:return bMelee?FString::Printf(TEXT("Attack speed +%d%%; basic attack damage +%.1f%%"),6*Rank,1.5f*V):FString::Printf(TEXT("Chain jumps +%d; damage kept per chain +%.1f%%"),Rank,1.5f*V);
    case 32:return bMelee?FString::Printf(TEXT("+%.0f%% basic attack range; +%.1f%% basic attack damage"),5*V,2.5f*V):FString::Printf(TEXT("+%.0f%% basic attack range; +%.0f%% projectile speed; +%.0f jump distance; +%.1f%% damage kept per jump"),5*V,10*V,45*V,2.5f*V);
    case 33:
    {
        const int32 Bonus=PreviewSilverVolleyAttackBonus(Rank,Q);
        return bMelee?FString::Printf(TEXT("%d extra basic attack%s per cycle; +%.0f%% basic attack damage. Attacks are evenly spaced."),Bonus,Bonus==1?TEXT(""):TEXT("s"),3*V):
            FString::Printf(TEXT("%d extra projectile%s per basic attack; +%.0f%% projectile damage"),Bonus,Bonus==1?TEXT(""):TEXT("s"),3*V);
    }
    case 34:return FString::Printf(TEXT("+%.0f%% critical hit chance; +%.0f%% critical hit damage"),3*V,10*V);
    case 35:return TEXT("5 arrows every third basic attack; 65% basic attack damage each; 2 jumps, each keeping 75% damage");
    case 36:case 37:case 38:case 39:case 44:case 45:
    {
        const float B=10.f+(Mode?Mode->Level:1)*.8f;
        const float DM=Mode&&Mode->Hero?Mode->Hero->Stats.SummonDamageMultiplier:1.f;
        const float Speed=Mode&&Mode->Hero?Mode->Hero->Stats.SummonAttackSpeedMultiplier:1.f;
        const float Life=Mode&&Mode->Hero?Mode->Hero->Stats.SummonDurationMultiplier:1.f;
        const float HP=Mode&&Mode->Hero?Mode->Hero->Stats.SummonHealthMultiplier:1.f;
        int Count=I==39?1:I>=44?6:I==38?Rank:1+Rank;
        float D=I==36?1+.2f*V:I==37?.8f+.15f*V:I==38?1+.2f*V:I==39?1.8f+.4f*V:I==44?1.7f:1.4f;
        if((I==37||I==45)&&(I==45||GetRank(TEXT("ProcessionOfStyx"))))D*=1.35f;
        const float Interval=I==36?1.f:I==37?.85f:I==38?1.3f:I==39?1.35f:I==44?.9f:.8f;
        const float Dur=I==36?28:I==37?22:I==38?26:I==39?32:I==44?40:35;
        const float Health=I==36?55:I==37?36:I==38?38:I==39?100+18*V:I==44?85:50;
        FString Result=FString::Printf(TEXT("Summons: %d; %.0f damage every %.2fs; %.0f health; %.0fs lifetime. Replace every 0.8s, summon limit applies."),Count,B*D*DM,FMath::Max(.15f,Interval/Speed),Health*HP,Dur*Life);
        if(I==37||I==45)Result+=TEXT(" Curse: +10% damage taken for 3s.");
        if(I==44||I==45)Result+=TEXT(" +6 summon limit.");
        if(I==45)Result+=TEXT(" +35% damage for all ghosts.");
        return Result;
    }
    case 40:return FString::Printf(TEXT("+%.0f%% summon damage; +%.0f%% summon attack speed; +%d summon limit"),18*V,8*V,Rank);
    case 41:return FString::Printf(TEXT("1 soul per 4 kills and every %.1fs; 3 souls summon up to %d ghosts for %.0fs; hold up to 6 souls"),FMath::Max(2.f,8-V),1+Rank,12.f*(Mode&&Mode->Hero?Mode->Hero->Stats.SummonDurationMultiplier:1.f));
    case 42:return FString::Printf(TEXT("+%.0f%% summon lifetime; +%.0f%% summon health"),25*V,20*V);
    case 43:return FString::Printf(TEXT("%.0f damage; %.0f radius; 2s cooldown. Curse: +20%% damage taken for 4s"),14*V*(1+(Mode?Mode->Level:1)*.05f),160*A);
    case 46:return FString::Printf(TEXT("+%.0f%% movement speed"),7*V);
    case 47:return FString::Printf(TEXT("+%.0f%% attack speed"),10*V);
    case 48:return FString::Printf(TEXT("+%.0f%% movement speed and +%.0f%% attack speed for 3s after dodging"),10*V,8*V);
    case 49:return FString::Printf(TEXT("Restore %.1f health when dodging; %.0f%% shorter dodge recharge"),ARogueHero::ScaleCombatHealing(2*V),100*(1-FMath::Max(.4f,1-.05f*V)));
    case 50:return FString::Printf(TEXT("+%.0f%% pickup range; +%.0f%% XP earned"),15*V,4*V);
    case 51:return FString::Printf(TEXT("30%% shorter power cooldowns; %.0f damage every %.1fs; 70%% slow for 3s"),55*S,Period(6));
    case 52:return FString::Printf(TEXT("+%.0f%% basic attack range; wider hits. Ordinary bonuses cap at 5x; named bonuses apply afterward."),25*V);
    case 53:
    {
        const FRogueStats Stats=Mode&&Mode->Hero?Mode->Hero->Stats:FRogueStats();
        const float Concord=GetRank(TEXT("WildConcord"))>0?1.25f:1.f;
        const int32 Desired=1+Rank+(GetRank(TEXT("WildConcord"))>0?1:0);
        return FString::Printf(TEXT("%d wolves; %.1f damage every %.2fs; %.0f health; %.0fs lifetime. Replace every 0.8s, summon limit applies."),
            Stats.WolfLimitOverride>0?FMath::Min(Desired,Stats.WolfLimitOverride):Desired,
            (10.f+.8f*(Mode?Mode->Level:1))*(1+.20f*V)*Stats.SummonDamageMultiplier*Stats.WolfDamageMultiplier*Concord,
            FMath::Max(.15f,1.f/Stats.SummonAttackSpeedMultiplier),(45+20*V)*Stats.SummonHealthMultiplier*Stats.WolfHealthMultiplier,24*Stats.SummonDurationMultiplier);
    }
    case 54:case 55:case 56:
    {
        const float Concord=GetRank(TEXT("WildConcord"))>0?1.25f:1.f;
        const float RadiusScale=A*(1+.15f*GetValue(TEXT("WildGrowth"))+(GetRank(TEXT("WildConcord"))>0?.15f:0.f));
        if(I==54)
        {
            const float Slow=100*FMath::Min(.65f,.25f+.05f*V);
            return FString::Printf(TEXT("%d vines, %.0f range; %.1f damage every %.1fs. Slow: %.0f%% for 2s; elites %.0f%% for 1.2s; bosses %.0f%% for 0.6s."),2+Rank,(300+60*V)*RadiusScale,(16+14*V)*S*Concord,Period(4),Slow,Slow*.60f,Slow*.35f);
        }
        if(I==55)return FString::Printf(TEXT("%.0f radius; %.1f damage every 1s"),(120+35*V)*RadiusScale,(4+4*V)*S*Concord);
        return FString::Printf(TEXT("%d rocks; %.0f orbit radius; %.0f rock radius; %.1f damage each; each reforms in %.2fs"),FMath::Min(5,1+Rank+(GetRank(TEXT("WildConcord"))>0?1:0)),(100+10*V)*RadiusScale,(18+2*V)*FMath::Sqrt(RadiusScale),(12+10*V)*S*Concord,5.f/((1+.10f*FMath::Max(0.f,V-1))*(1+.20f*GetValue(TEXT("LivingStone")))));
    }
    case 57:return FString::Printf(TEXT("+%.0f%% range for Thornlash, Bird Swarm and Stone Ward"),15*V);
    case 58:return FString::Printf(TEXT("+%.0f%% summon damage; +%.0f%% summon attack speed"),12*V,8*V);
    case 59:return FString::Printf(TEXT("Each rock reforms in %.2fs; +%.0f maximum health."),5.f/((1+.10f*FMath::Max(0.f,GetValue(TEXT("StoneWard"))-1))*(1+.20f*V)),8*V);
    case 60:return TEXT("+25% Pan damage; +15% Pan range; +1 wolf and +1 rock for powers you own. Summon limit still applies.");
    }
    return FString();
}
FString URogueDivinity::DescribeEffect(int32 I) const
{
    if(!GetDefinitions().IsValidIndex(I)) return FString();
    FString Result=GetDefinitions()[I].Description;
    if(GetDefinitions()[I].Id==TEXT("SilverVolley"))
    {
        const TCHAR* Attacks=Mode&&Mode->Hero&&Mode->Hero->IsMeleeWeapon()?TEXT("attacks"):TEXT("projectiles");
        const int32 Bonus=GetSilverVolleyAttackBonus();
        return Bonus>0?FString::Printf(TEXT("Increase the number of basic %s by %d."),Attacks,Bonus):
            FString::Printf(TEXT("Increase the number of basic %s."),Attacks);
    }
    if(Mode && Mode->Hero && Mode->Hero->IsMeleeWeapon())
    {
        if(I==31) Result=TEXT("Basic attacks are faster and deal more damage.");
        else if(I==32) Result=TEXT("Basic attacks reach farther and deal more damage.");
        else Result.ReplaceInline(TEXT("volley"),TEXT("strike"));
    }
    return Result;
}
FString URogueDivinity::DescribePower(int32 I) const
{
    if(!Mode||!GetDefinitions().IsValidIndex(I))return FString();
    const auto& D=GetDefinitions()[I];
    FString Text=DescribeEffect(I)+TEXT("\n")+DescribeAt(I,Mode->BoonRank(I),GetRarity(D.Id));
    const float T=GetCooldownRemaining(D.Id);if(T>0.f)Text+=FString::Printf(TEXT("\nReady in %.1fs"),T);
    return Text;
}
FString URogueDivinity::DescribeChoice(int32 Slot) const
{
    if(!Mode||!Mode->BoonChoices.IsValidIndex(Slot)||!Mode->BoonChoiceRarities.IsValidIndex(Slot))return FString();
    const int I=Mode->BoonChoices[Slot];const auto& D=GetDefinitions()[I];const int Rank=Mode->BoonRank(I);
    if(D.Id==TEXT("SilverVolley"))
    {
        const bool bMelee=Mode->Hero&&Mode->Hero->IsMeleeWeapon();
        const int32 NextRank=FMath::Min(Rank+1,D.MaxRank);
        const ERogueRarity NextQuality=static_cast<ERogueRarity>(FMath::Max(int(GetRarity(D.Id)),int(Mode->BoonChoiceRarities[Slot])));
        const int32 CurrentBonus=GetSilverVolleyAttackBonus();
        const int32 NextBonus=PreviewSilverVolleyAttackBonus(NextRank,NextQuality);
        const int32 CurrentCount=FMath::Clamp(Mode->Hero?Mode->Hero->Stats.ProjectileCount:1+CurrentBonus,1,11);
        const int32 NextCount=FMath::Min(11,CurrentCount+NextBonus-CurrentBonus);
        const TCHAR* Unit=bMelee?TEXT("attacks per cycle"):TEXT("projectiles per volley");
        const TCHAR* CurrentUnit=CurrentCount==1?(bMelee?TEXT("attack per cycle"):TEXT("projectile per volley")):Unit;
        const TCHAR* Damage=bMelee?TEXT("basic attack damage"):TEXT("projectile damage");
        const int32 Added=NextCount-CurrentCount;
        const FString Summary=Added>0?FString::Printf(TEXT("Increase the number of basic %s by %d."),
            bMelee?TEXT("attacks"):TEXT("projectiles"),Added):TEXT("Increase basic attack damage.");
        const FString Gain=NextRank==Rank?TEXT("Rarity upgrade; attack count unchanged."):
            Added==0?TEXT("Attack limit reached (11); damage still improves."):
            FString::Printf(TEXT("+%d %s%s this rank.%s"),Added,bMelee?TEXT("melee attack"):TEXT("projectile"),Added==1?TEXT(""):TEXT("s"),
                Added<NextBonus-CurrentBonus?TEXT(" Limited to 11 total."):TEXT(""));
        return Summary+FString::Printf(TEXT("\n\nNow: %d %s; +%.0f%% %s\n\nNext: %s\n%d -> %d %s; +%.0f%% %s"),
            CurrentCount,CurrentUnit,3*Rank*QualityMultiplier(GetRarity(D.Id)),Damage,*Gain,
            CurrentCount,NextCount,Unit,3*NextRank*QualityMultiplier(NextQuality),Damage);
    }
    return DescribeEffect(I)+TEXT("\n\nNow: ")+DescribeAt(I,Rank,GetRarity(D.Id))+TEXT("\n\nNext: ")+DescribeAt(I,FMath::Min(Rank+1,D.MaxRank),Mode->BoonChoiceRarities[Slot]);
}
