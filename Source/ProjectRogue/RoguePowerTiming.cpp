#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePowerEvolution.h"
#include "RoguePowerUpgrades.h"
#include "RogueWeaponBalance.h"
#include "RoguePassageBalance.h"

namespace
{
bool IsSummon(FName Id)
{
    return Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx")||Id==TEXT("OssuaryArchers")||
        Id==TEXT("GraveCaptain")||Id==TEXT("ArmyOfForgotten")||Id==TEXT("ProcessionOfStyx")||
        Id==TEXT("AlphaPack")||Id==TEXT("SoulHarvest");
}
float TimedBase(FName Id)
{
    static const TMap<FName,float> Periods={
        {TEXT("Thunderbolt"),3.f},{TEXT("StaticField"),4.f},{TEXT("OlympianTempest"),6.f},
        {TEXT("BloodNova"),5.f},{TEXT("WarCry"),9.f},{TEXT("FrostNova"),4.5f},
        {TEXT("EternalWinter"),7.f},{TEXT("TidalWave"),4.f},{TEXT("Undertow"),5.f},
        {TEXT("Deluge"),8.f},{TEXT("SacredGround"),6.f},{TEXT("UnbrokenOath"),30.f},
        {TEXT("StolenTime"),6.f},{TEXT("Thornlash"),4.f},{TEXT("EmberFan"),3.8f},
        {TEXT("FaultLine"),4.5f},{TEXT("GraniteRing"),5.f},{TEXT("MoonScythe"),FRogueMoonScytheProfile::BaseCooldown},
        {TEXT("PestilentBloom"),5.f},{TEXT("FrozenSpikes"),4.2f}};
    return Periods.FindRef(Id);
}
}

FName URogueDivinity::ResolveCadenceParent(FName Id) const
{
    const auto Category=GetCategory(Id);
    if(Category==ERoguePowerCategory::WeaponUpgrade)
        return Mode&&Mode->Hero&&GetPowerParent(Id)==GetWeaponPowerId(Mode->Hero->GetActiveWeapon())?GetPowerParent(Id):NAME_None;
    if(Mode&&Mode->Hero&&Id==GetWeaponPowerId(Mode->Hero->GetActiveWeapon()))return Id;
    const FName Parent=Category==ERoguePowerCategory::PowerUpgrade?GetPowerParent(Id):Id;
    // War Cry is a timed self-contained passive. Its own purchases improve its
    // pulse, but shared passives never invest in any acquired power's cadence.
    return (GetCategory(Parent)==ERoguePowerCategory::Power||Parent==TEXT("WarCry"))&&GetRank(Parent)>0?Parent:NAME_None;
}

double URogueDivinity::GetCadencePurchaseGain(FName Id,int32 NextRank,ERogueRarity NextRarity) const
{
    // These sword upgrades invest only in their stated damage or reach. Keep
    // this guard shared by previews, rank purchases and rarity-only promotions.
    if(Id==TEXT("Sword.HonedEdge")||Id==TEXT("Sword.WideArc"))return 0.;
    const FName Parent=ResolveCadenceParent(Id);
    if(Parent.IsNone()||NextRank<=0||int(NextRarity)>int(ERogueRarity::Legendary))return 0.;
    const int32 OldRank=GetRank(Id);
    if(Id==Parent&&OldRank<=0)return 0.;
    const double Before=double(OldRank)*QualityMultiplier(GetRarity(Id));
    const double After=double(NextRank)*QualityMultiplier(NextRarity);
    if(After<=Before)return 0.;
    double Gain=RoguePassageBalance::PurchaseTempo(Parent)*(After-Before);
    // A specialization may carry an explicit recovery drawback. Preserve its
    // authored effect, but ensure the total committed upgrade still attacks
    // faster, including late purchases after extensive other investment.
    const FString Name=Id.ToString();
    if(Name.StartsWith(TEXT("PowerMight."))||Name.StartsWith(TEXT("PowerReach.")))
    {
        const bool Might=Name.StartsWith(TEXT("PowerMight."));
        const auto A=RoguePowerEvolution::Specialization(Parent,Might?float(Before):0.f,Might?0.f:float(Before));
        const auto B=RoguePowerEvolution::Specialization(Parent,Might?float(After):0.f,Might?0.f:float(After));
        if(B.Tempo>A.Tempo)Gain+=(1.+PowerCadenceInvestment.FindRef(Parent))*(double(B.Tempo)/A.Tempo-1.);
    }
    return Gain;
}

double URogueDivinity::GetPowerCadenceInvestment(FName Id,FName OverrideId,int32 OverrideRank,ERogueRarity OverrideRarity) const
{
    const FName Parent=ResolveCadenceParent(Id);
    if(Parent.IsNone())return 0.;
    const double Investment=PowerCadenceInvestment.FindRef(Parent);
    return Investment+(ResolveCadenceParent(OverrideId)==Parent?GetCadencePurchaseGain(OverrideId,OverrideRank,OverrideRarity):0.);
}

int64 URogueDivinity::GetPowerCadenceImprovementCount(FName Id) const
{return PowerCadenceImprovements.FindRef(ResolveCadenceParent(Id));}

void URogueDivinity::RecordPowerCadenceImprovement(FName Id,int32 NextRank,ERogueRarity NextRarity)
{
    const double Gain=GetCadencePurchaseGain(Id,NextRank,NextRarity);
    if(Gain<=0.)return;
    const FName Parent=ResolveCadenceParent(Id);
    PowerCadenceInvestment.FindOrAdd(Parent)+=Gain;
    ++PowerCadenceImprovements.FindOrAdd(Parent);
}

float URogueDivinity::GetPowerTempoMultiplierAt(FName Id,FName OverrideId,int32 OverrideRank,ERogueRarity OverrideRarity) const
{
    const auto Value=[&](FName Entry){return Entry==OverrideId?OverrideRank*QualityMultiplier(OverrideRarity):GetValue(Entry);};
    float Cadence=GetPowerUpgradeValue(Id,TEXT("Cadence"));
    if(const auto* Upgrade=RoguePowerUpgrades::Find(OverrideId);Upgrade&&Upgrade->ParentId==Id)
        Cadence+=RoguePowerUpgrades::Value(*Upgrade,TEXT("Cadence"),OverrideRank,OverrideRarity)-
            RoguePowerUpgrades::Value(*Upgrade,TEXT("Cadence"),GetRank(OverrideId),GetRarity(OverrideId));
    return RoguePowerEvolution::Specialization(Id,Value(FName(*(TEXT("PowerMight.")+Id.ToString()))),
        Value(FName(*(TEXT("PowerReach.")+Id.ToString())))).Tempo/((1.f+Cadence)*(1.+GetPowerCadenceInvestment(Id,OverrideId,OverrideRank,OverrideRarity)));
}

float URogueDivinity::GetPowerCooldownMultiplierAt(FName OverrideId,int32 OverrideRank) const
{
    float Global=Mode&&Mode->Hero?Mode->Hero->Stats.CooldownMultiplier:1.f;
    // A first Stolen Time acquisition changes the hero's global cooldown after
    // RefreshStats. Preview that grant once, without mutating the hero or ranks.
    if(OverrideId==TEXT("StolenTime")&&OverrideRank>0&&GetRank(OverrideId)<=0)
        Global=FMath::Clamp(Global*.7f,.25f,2.f);
    return Global;
}

float URogueDivinity::GetPowerInterval(FName Id,float BasePeriod,FName OverrideId,int32 OverrideRank,ERogueRarity OverrideRarity) const
{
    const float Global=GetPowerCooldownMultiplierAt(OverrideId,OverrideRank);
    // No practical offensive floor: every successful investment keeps reducing
    // the actual period. Healing uses its separate protected source timers.
    return FMath::Max(UE_SMALL_NUMBER,BasePeriod*Global*GetPowerTempoMultiplierAt(Id,OverrideId,OverrideRank,OverrideRarity));
}

float URogueDivinity::GetPowerCadenceSeconds(FName Id,FName OverrideId,int32 OverrideRank,ERogueRarity OverrideRarity) const
{
    const float Tempo=GetPowerTempoMultiplierAt(Id,OverrideId,OverrideRank,OverrideRarity);
    if(Mode&&Mode->Hero&&Id==GetWeaponPowerId(Mode->Hero->GetActiveWeapon()))
    {
        float Interval=Mode->Hero->GetCombatStats().AttackInterval*Tempo/GetPowerTempoMultiplier(Id);
        const float Rate=OverrideId==TEXT("Sword.MeasuredCuts")?.10f:
            OverrideId==TEXT("Spear.Flurry")||OverrideId==TEXT("Staff.SwiftIncantation")?.03f:0.f;
        if(Rate>0.f)Interval*=(1.f+Rate*GetValue(OverrideId))/(1.f+Rate*OverrideRank*QualityMultiplier(OverrideRarity));
        return FMath::Max(RogueWeaponBalance::TechnicalIntervalSafeguard,Interval);
    }
    if(Id==TEXT("Riptide")||Id==TEXT("DivineReprisal")||Id==TEXT("WildHunt"))
        return (Id==TEXT("Riptide")?5.f:Id==TEXT("DivineReprisal")?4.f:3.f)*
            (Mode&&Mode->Hero?Mode->Hero->GetCombatStats().AttackInterval:1.f)*Tempo;
    if(Id==TEXT("StoneWard"))
    {
        const float Living=OverrideId==TEXT("LivingStone")?OverrideRank*QualityMultiplier(OverrideRarity):GetValue(TEXT("LivingStone"));
        float Speed=GetPowerUpgradeValue(Id,TEXT("Speed"));
        if(const auto* Upgrade=RoguePowerUpgrades::Find(OverrideId);Upgrade&&Upgrade->ParentId==Id)
            Speed+=RoguePowerUpgrades::Value(*Upgrade,TEXT("Speed"),OverrideRank,OverrideRarity)-
                RoguePowerUpgrades::Value(*Upgrade,TEXT("Speed"),GetRank(OverrideId),GetRarity(OverrideId));
        return 360.f*Tempo/(112.5f*(1.f+.20f*Living)*(1.f+Speed));
    }
    if(IsSummon(Id))
    {
        const float Base=Id==TEXT("ShadesOfStyx")?.85f:Id==TEXT("OssuaryArchers")?1.3f:
            Id==TEXT("GraveCaptain")?1.35f:Id==TEXT("ArmyOfForgotten")?.9f:Id==TEXT("ProcessionOfStyx")?.8f:1.f;
        const float Speed=Mode&&Mode->Hero?FMath::Max(.001f,Mode->Hero->Stats.SummonAttackSpeedMultiplier):1.f;
        return FMath::Max(UE_SMALL_NUMBER,Base*Tempo/Speed);
    }
    if(Id==TEXT("BirdSwarm"))
    {
        // Pulse speed is local to this flock, independent of global cooldown.
        return Tempo;
    }
    if(Id==TEXT("CinderTrail"))
    {
        const float V=OverrideId==Id?OverrideRank*QualityMultiplier(OverrideRarity):GetValue(Id);
        const float Global=GetPowerCooldownMultiplierAt(OverrideId,OverrideRank);
        return FMath::Max(UE_SMALL_NUMBER,.5f*Global*Tempo/(1.f+.08f*FMath::Max(0.f,V-1.f)));
    }
    // Trigger recovery remains separate from automatic casts and healing timers.
    if(Id==TEXT("IonSparks"))return .6f*Tempo;
    if(Id==TEXT("WrathOfAres"))return .3f*Tempo;
    if(Id==TEXT("Retaliation"))return Tempo;
    if(Id==TEXT("FuneralRites")||Id==TEXT("SearingBrand"))return 2.f*Tempo;
    const float Base=TimedBase(Id);
    return Base>0.f?GetPowerInterval(Id,Base,OverrideId,OverrideRank,OverrideRarity):0.f;
}

FString URogueDivinity::GetPowerCadenceLabel(FName Id) const
{
    if(Mode&&Mode->Hero&&Id==GetWeaponPowerId(Mode->Hero->GetActiveWeapon()))return TEXT("Time between basic attacks");
    if(Id==TEXT("Riptide")||Id==TEXT("DivineReprisal")||Id==TEXT("WildHunt"))return TEXT("Average time between triggers at current weapon speed");
    if(Id==TEXT("StoneWard"))return TEXT("Time per stone orbit");
    if(IsSummon(Id))return TEXT("Time between summon attacks");
    if(Id==TEXT("BirdSwarm")||Id==TEXT("CinderTrail"))return TEXT("Time between damage pulses");
    if(Id==TEXT("IonSparks")||Id==TEXT("WrathOfAres")||Id==TEXT("Retaliation")||Id==TEXT("FuneralRites")||Id==TEXT("SearingBrand"))
        return TEXT("Trigger cooldown");
    return TEXT("Time between casts");
}

int32 URogueDivinity::GetNextRank(int32 Index) const
{
    if(!Mode||!GetDefinitions().IsValidIndex(Index))return 0;
    const auto& D=GetDefinitions()[Index];
    const int32 Maximum=D.bRepeatable?MAX_int32-1:D.MaxRank;
    const int32 Current=FMath::Clamp(Mode->BoonRank(Index),0,Maximum);
    return Current<Maximum?Current+1:Maximum;
}

bool URogueDivinity::HasMeaningfulUpgrade(int32 Index,ERogueRarity OfferedRarity) const
{
    if(!Mode||!GetDefinitions().IsValidIndex(Index)||!Mode->BoonRanks.IsValidIndex(Index)||!Mode->BoonRarities.IsValidIndex(Index)||
        int(OfferedRarity)>int(ERogueRarity::Legendary))return false;
    const auto& D=GetDefinitions()[Index];const int32 Current=Mode->BoonRank(Index),Next=GetNextRank(Index);
    const auto Category=GetCategory(D.Id);
    if(Category==ERoguePowerCategory::PowerUpgrade&&GetRank(GetPowerParent(D.Id))<=0)return false;
    if(Category==ERoguePowerCategory::WeaponUpgrade&&(!Mode->Hero||GetPowerParent(D.Id)!=GetWeaponPowerId(Mode->Hero->GetActiveWeapon())))return false;
    const auto Owned=GetRarity(D.Id);
    if(D.bLegendaryOnly&&OfferedRarity!=ERogueRarity::Legendary)return false;
    if(RoguePowerEvolution::Find(D.Id))
        return OfferedRarity==ERogueRarity::Common&&(D.bRepeatable?Next>Current:Current==0);
    if(Next<=Current&&int(OfferedRarity)<=int(Owned))return false;
    const auto Quality=static_cast<ERogueRarity>(FMath::Max(int(Owned),int(OfferedRarity)));
    if(const auto* Upgrade=RoguePowerUpgrades::Find(D.Id))
    {
        for(const auto& Effect:Upgrade->Effects)
        {
            if(Effect.CommonIncrement<=0.f)continue;
            if(Effect.Stat==TEXT("Cadence"))
            {
                const float Before=GetPowerCadenceSeconds(Upgrade->ParentId);
                if(Before>0.f&&GetPowerCadenceSeconds(Upgrade->ParentId,D.Id,Next,Quality)<Before-UE_SMALL_NUMBER)return true;
            }
            else if(RoguePowerUpgrades::Value(*Upgrade,Effect.Stat,Next,Quality)>
                RoguePowerUpgrades::Value(*Upgrade,Effect.Stat,Current,Owned)+UE_SMALL_NUMBER)return true;
        }
        return false;
    }
    const FString Name=D.Id.ToString();
    if(Name.StartsWith(TEXT("PowerMight."))||Name.StartsWith(TEXT("PowerReach.")))
    {
        const FName Parent=GetPowerParent(D.Id);const bool Might=Name.StartsWith(TEXT("PowerMight."));
        const float Before=Current*QualityMultiplier(Owned),After=Next*QualityMultiplier(Quality);
        const auto A=RoguePowerEvolution::Specialization(Parent,Might?Before:0.f,Might?0.f:Before);
        const auto B=RoguePowerEvolution::Specialization(Parent,Might?After:0.f,Might?0.f:After);
        if(B.Damage>A.Damage+UE_SMALL_NUMBER||B.Area>A.Area+UE_SMALL_NUMBER)return true;
        const float Period=GetPowerCadenceSeconds(Parent);
        if(Period>0.f)return GetPowerCadenceSeconds(Parent,D.Id,Next,Quality)<Period-UE_SMALL_NUMBER;
        // Orbit/weapon-trigger specializations still have their existing tempo effect.
        return B.Tempo<A.Tempo-UE_SMALL_NUMBER;
    }
    // Ordinary ranks and rarity gains also invest in their own source cadence.
    return true;
}
