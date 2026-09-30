#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePowerEvolution.h"
#include "RoguePowerUpgrades.h"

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

float URogueDivinity::GetPowerTempoMultiplierAt(FName Id,FName OverrideId,int32 OverrideRank,ERogueRarity OverrideRarity) const
{
    const auto Value=[&](FName Entry){return Entry==OverrideId?OverrideRank*QualityMultiplier(OverrideRarity):GetValue(Entry);};
    float Cadence=GetPowerUpgradeValue(Id,TEXT("Cadence"));
    if(const auto* Upgrade=RoguePowerUpgrades::Find(OverrideId);Upgrade&&Upgrade->ParentId==Id)
        Cadence+=RoguePowerUpgrades::Value(*Upgrade,TEXT("Cadence"),OverrideRank,OverrideRarity)-
            RoguePowerUpgrades::Value(*Upgrade,TEXT("Cadence"),GetRank(OverrideId),GetRarity(OverrideId));
    return RoguePowerEvolution::Specialization(Id,Value(FName(*(TEXT("PowerMight.")+Id.ToString()))),
        Value(FName(*(TEXT("PowerReach.")+Id.ToString())))).Tempo/(1.f+Cadence);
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
    return FMath::Max(.25f,BasePeriod*Global*GetPowerTempoMultiplierAt(Id,OverrideId,OverrideRank,OverrideRarity));
}

float URogueDivinity::GetPowerCadenceSeconds(FName Id,FName OverrideId,int32 OverrideRank,ERogueRarity OverrideRarity) const
{
    const float Tempo=GetPowerTempoMultiplierAt(Id,OverrideId,OverrideRank,OverrideRarity);
    if(IsSummon(Id))
    {
        const float Base=Id==TEXT("ShadesOfStyx")?.85f:Id==TEXT("OssuaryArchers")?1.3f:
            Id==TEXT("GraveCaptain")?1.35f:Id==TEXT("ArmyOfForgotten")?.9f:Id==TEXT("ProcessionOfStyx")?.8f:1.f;
        const float Speed=Mode&&Mode->Hero?FMath::Max(.001f,Mode->Hero->Stats.SummonAttackSpeedMultiplier):1.f;
        return FMath::Max(.001f,Base*Tempo/Speed);
    }
    if(Id==TEXT("BirdSwarm"))
    {
        // Its damage pulses intentionally ignore global cooldown and Breadth.
        float Cadence=GetPowerUpgradeValue(Id,TEXT("Cadence"));
        if(const auto* Upgrade=RoguePowerUpgrades::Find(OverrideId);Upgrade&&Upgrade->ParentId==Id)
            Cadence+=RoguePowerUpgrades::Value(*Upgrade,TEXT("Cadence"),OverrideRank,OverrideRarity)-
                RoguePowerUpgrades::Value(*Upgrade,TEXT("Cadence"),GetRank(OverrideId),GetRarity(OverrideId));
        return 1.f/(1.f+Cadence);
    }
    if(Id==TEXT("CinderTrail"))
    {
        const float V=OverrideId==Id?OverrideRank*QualityMultiplier(OverrideRarity):GetValue(Id);
        const float Global=GetPowerCooldownMultiplierAt(OverrideId,OverrideRank);
        return FMath::Max(.15f,.5f*Global*Tempo/(1.f+.08f*FMath::Max(0.f,V-1.f)));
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
    // Ordinary power ranks may improve damage, range, count or status while
    // retaining their cadence. Equal rounded text is not proof of a no-op.
    return true;
}
