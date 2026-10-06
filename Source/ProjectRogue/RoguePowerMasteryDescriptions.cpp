#include "RogueDivinity.h"
#include "RogueNumberFormatting.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueDamage.h"
#include "RogueRunReport.h"
#include "RoguePowerEvolution.h"
#include "RoguePowerUpgrades.h"

FString URogueDivinity::DescribeMasteryAt(FName Id,int32 Rank,ERogueRarity Rarity) const
{
    if(RoguePowerUpgrades::Find(Id))
    {
        return RoguePowerUpgrades::Describe(Id,Rank,Rarity);
    }
    if(const auto* Evolution=RoguePowerEvolution::Find(Id))
    {
        if(Id==RoguePowerEvolution::MakeId(TEXT("MoonScythe"),TEXT("TwinMoons")))
        {
            const int32 Count=1+FMath::Clamp(Rank,0,MAX_int32-1);
            if(GetAscensionBranch(TEXT("MoonScythe"))>0)
                return FString::Printf(TEXT("%d crescent%s per cast; each deals %d%% of its damage before Lunar Volley."),
                    Count,Count==1?TEXT(""):TEXT("s"),Rank>0?70:100);
            return FString::Printf(TEXT("%d crescent%s per cast; each deals %d%% of normal crescent damage."),
                Count,Count==1?TEXT(""):TEXT("s"),Rank>0?70:100);
        }
        if(Rank<=0)return TEXT("Not learned");
        if(Id==RoguePowerEvolution::MakeId(TEXT("WrathOfAres"),TEXT("BloodInheritance"))||
            Id==RoguePowerEvolution::MakeId(TEXT("WildHunt"),TEXT("BarbedFlight")))
        {
            const float Bonus=Mode&&Mode->Hero?Mode->Hero->Stats.DamageTypeBonuses.Get(ERogueDamageType::Physical):0.f;
            const float Harvest=Mode&&Mode->Hero&&Mode->Hero->HasKeystone(TEXT("Hoplite.BloodHarvest"))?1.25f:1.f;
            return FString::Printf(TEXT("%s apply bleeding for 3s: %.0f damage/sec. Bleeds refresh the strongest effect.%s"),
                Evolution->ParentId==TEXT("WildHunt")?TEXT("Wild Hunt's original arrows"):TEXT("Wrath of Ares explosions"),
                3.f*DamageScale()*GetPowerDamageMultiplier(Evolution->ParentId)*(1.f+Bonus)*Harvest,
                Evolution->ParentId==TEXT("WildHunt")?TEXT(" Split arrows do not bleed."):TEXT(""));
        }
        if(Id==RoguePowerEvolution::MakeId(TEXT("IonSparks"),TEXT("Fork")))
        {
            if(GetAscensionBranch(TEXT("IonSparks"))>0)return TEXT("Expand this Evolution's branching lightning networks.");
            return FString::Printf(TEXT("Ion Sparks jumps to a second distinct enemy within %.0f range, dealing 50%% of the first spark's damage."),450.f*GetPowerAreaMultiplier(TEXT("IonSparks")));
        }
        return Evolution->Description;
    }
    const float V=Rank*QualityMultiplier(Rarity);
    const float TypeBonus=Mode&&Mode->Hero?Mode->Hero->Stats.DamageTypeBonuses.Get(RogueDamage::TypeForSource(URogueRunReport::PowerSource(Id))):0.f;
    const float Damage=DamageScale()*GetPowerDamageMultiplier(Id)*(1.f+TypeBonus);
    const float Area=(Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f)*GetPowerAreaMultiplier(Id);
    const FString Name=Id.ToString();
    const bool Potency=Name.StartsWith(TEXT("PowerMight.")),Breadth=Name.StartsWith(TEXT("PowerReach."));
    if(Potency||Breadth)
    {
        const FName Parent=GetPowerParent(Id);
        const auto Spec=RoguePowerEvolution::Specialization(Parent,Potency?V:0.f,Breadth?V:0.f);
        if(Parent==TEXT("SearingBrand"))return Potency?
            FString::Printf(TEXT("Searing Brand damage +%.0f%%; base recovery time +%.0f%%. This purchase's cadence gain offsets the recovery penalty and shortens the final recovery."),100*(Spec.Damage-1),100*(Spec.Tempo-1)):
            FString::Printf(TEXT("Searing Brand recharges in %.0f%% less time; damage -%.0f%%."),100*(1-Spec.Tempo),100*(1-Spec.Damage));
        if(Parent==TEXT("CinderTrail"))return Potency?
            FString::Printf(TEXT("Cinder Trail damage +%.0f%%; patch radius -%.0f%%."),100*(Spec.Damage-1),100*(1-Spec.Area)):
            FString::Printf(TEXT("Cinder Trail patch radius and lifetime +%.0f%%; damage tick interval -%.0f%%; damage -%.0f%%."),100*(Spec.Area-1),100*(1-Spec.Tempo),100*(1-Spec.Damage));
        if(Potency)return FString::Printf(TEXT("Power damage +%.0f%%; area and range -%.0f%%. Summons instead lose %.0f%% health and lifetime."),100*(Spec.Damage-1),100*(1-Spec.Area),100*(1-Spec.Area));
        return FString::Printf(TEXT("Power area and range +%.0f%%; damage -%.0f%%. Timed powers recharge in %.0f%% less time. Summons instead gain %.0f%% health and lifetime; attack intervals are %.0f%% shorter."),100*(Spec.Area-1),100*(1-Spec.Damage),100*(1-Spec.Tempo),100*(Spec.Area-1),100*(1-Spec.Tempo));
    }
    if(Id==TEXT("EmberFan"))return FString::Printf(TEXT("A traveling fire front deals %.0f damage once per enemy every %s; %.0f reach in an 80-degree fan at %.0f speed. Burning: %.0f damage/sec for 3s."),GetPowerBaseDamageAt(Id,Rank,Rarity,(18.f+14.f*Rank)/32.f)*Damage,*RogueNumberFormatting::Seconds(GetPowerInterval(Id,3.8f,Id,Rank,Rarity)),260*Area,520.f*(1.f+GetPowerUpgradeValue(Id,TEXT("Speed"))),(2+2*V)*Damage);
    if(Id==TEXT("CinderTrail"))
    {
        const auto Trail=GetCinderTrailProfile(Rank,Rarity);
        return FString::Printf(TEXT("While moving: a %.0f-radius fire patch every %.0f distance, lasting %.1fs. %.0f fire damage every %s; overlapping patches do not stack. Burning: %.0f damage/sec for 3s. Up to 64 active patches."),Trail.Radius,Trail.Spacing,Trail.Lifetime,Trail.DamagePerTick*(1.f+TypeBonus),*RogueNumberFormatting::Seconds(Trail.TickInterval),Trail.BurningDPS*(1.f+TypeBonus));
    }
    if(Id==TEXT("FaultLine"))return FString::Printf(TEXT("%.0f earth damage per enemy every %s; %.0f reach. Each fissure advances for %.2fs."),(24+18*V)*Damage,*RogueNumberFormatting::Seconds(GetPowerInterval(Id,4.5f,Id,Rank,Rarity)),(420+20*V)*Area,.65f/(1.f+GetPowerUpgradeValue(Id,TEXT("Speed"))));
    if(Id==TEXT("GraniteRing"))return FString::Printf(TEXT("%.0f earth damage per enemy every %s; expands to %.0f radius over %.2fs."),(24+16*V)*Damage,*RogueNumberFormatting::Seconds(GetPowerInterval(Id,5,Id,Rank,Rarity)),(340+20*V)*Area,1.f/(1.f+GetPowerUpgradeValue(Id,TEXT("Speed"))));
    if(Id==TEXT("MoonScythe"))
    {
        const auto Blade=GetMoonScytheProfile(Rank,Rarity);
        FString Description=FString::Printf(TEXT("%d crescent%s every %s; %.0f magic damage per enemy per crescent. Travels %.0f distance at %.0f speed with a %.0f hit radius."),Blade.ProjectileCount,Blade.ProjectileCount==1?TEXT(""):TEXT("s"),*RogueNumberFormatting::Seconds(Blade.Cooldown),Blade.Damage*(1.f+TypeBonus),Blade.TravelRange,Blade.Speed,Blade.Radius);
        Description+=Blade.bReturnToPlayer?TEXT(" Returns to you at maximum distance or on hitting terrain, dealing 50% damage. Hits each enemy once per pass; no damage inside blocking terrain."):TEXT(" Pierces each enemy once; stops at solid terrain.");
        return Description;
    }
    if(Id==TEXT("PestilentBloom"))return FString::Printf(TEXT("Plant a bloom every %s; roots after 0.35s and lives for 4s. Grows to %.0f radius in %.2fs, then withers. %.0f magic damage every %s. Decay: %.0f damage/sec for 3s."),*RogueNumberFormatting::Seconds(GetPowerInterval(Id,5,Id,Rank,Rarity)),(145+12*V)*Area,1.f/(1.f+GetPowerUpgradeValue(Id,TEXT("GrowthSpeed"))),(5+4*V)*Damage,*RogueNumberFormatting::Seconds(GetPowerInterval(Id,.5f,Id,Rank,Rarity)),(2+2*V)*Damage);
    if(Id==TEXT("FrozenSpikes"))return FString::Printf(TEXT("Three ice eruptions advance up to %.0f distance every %s. %.0f ice damage once per enemy per sequence; %.0f eruption radius. Frost: %.0f%% slow for 2s."),(320+20*V)*Area*(1.f+GetPowerUpgradeValue(Id,TEXT("Range"))),*RogueNumberFormatting::Seconds(GetPowerInterval(Id,4.2f,Id,Rank,Rarity)),GetPowerBaseDamageAt(Id,Rank,Rarity,(22.f+18.f*Rank)/40.f)*Damage,70*Area,100*FMath::Min(.6f,.25f+.05f*V));
    if(Id==TEXT("SearingBrand"))return FString::Printf(TEXT("After a critical basic hit: a traveling strike deals %.0f fire damage, up to %.0f with stored heat. After its %s recovery, heat builds for %.2fs. Burning: %.0f damage/sec for %ds."),GetPowerBaseDamageAt(Id,Rank,Rarity,(12.f+14.f*Rank)/26.f)*Damage,1.5f*GetPowerBaseDamageAt(Id,Rank,Rarity,(12.f+14.f*Rank)/26.f)*Damage,*RogueNumberFormatting::Seconds(GetPowerCadenceSeconds(Id,Id,Rank,Rarity)),4.f/(1.f+GetPowerUpgradeValue(Id,TEXT("HeatGrowth"))),(3+2*V)*Damage,GetRank(RoguePowerEvolution::MakeId(Id,TEXT("LingeringBrand")))>0?5:3);
    if(Id==TEXT("Bow.DrawStrength")||Id==TEXT("Spear.TemperedPoint")||Id==TEXT("Staff.RunicFocus")||Id==TEXT("Sword.HonedEdge"))return FString::Printf(TEXT("Basic attack damage +%s%%"),*RogueNumberFormatting::Whole((Id==TEXT("Sword.HonedEdge")?20.f:30.f)*V));
    if(Id==TEXT("Bow.Fletching"))return FString::Printf(TEXT("Shoot Arrow range +%.0f%%; flight speed +%.0f%%"),8*V,15*V);
    if(Id==TEXT("Bow.Broadheads"))return FString::Printf(TEXT("Shoot Arrow pierces +%d enemies"),Rank);
    if(Id==TEXT("Bow.TwinShot"))return FString::Printf(TEXT("Shoot Arrow Echoes once; Echo damage +%d%% (50%% -> %d%% before other bonuses)"),6*Rank,50+6*Rank);
    if(Id==TEXT("Spear.LongHaft")||Id==TEXT("Sword.WideArc"))return FString::Printf(TEXT("Weapon power range +%.0f%%"),10*V);
    if(Id==TEXT("Spear.Flurry")||Id==TEXT("Staff.SwiftIncantation")||Id==TEXT("Sword.MeasuredCuts"))return FString::Printf(TEXT("Weapon power attack speed +%s%%"),*RogueNumberFormatting::Whole((Id==TEXT("Sword.MeasuredCuts")?10.f:3.f)*V));
    if(Id==TEXT("Spear.Impale"))return FString::Printf(TEXT("Spear Thrust damage +%.0f%% against enemies below 35%% health"),20*V);
    if(Id==TEXT("Staff.ArcaneReach"))return FString::Printf(TEXT("Staff Bolt range +%.0f%%; chain jumps +%d"),8*V,Rank);
    if(Id==TEXT("Staff.Resonance"))return FString::Printf(TEXT("Staff Bolt bursts deal %.0f%% weapon power damage in %.0f radius. 0.2s shared burst cooldown; original target excluded."),25*V,(65+20*V)*(Mode&&Mode->Hero?Mode->Hero->Stats.AreaMultiplier:1.f));
    if(Id==TEXT("Sword.MoonDance"))return FString::Printf(TEXT("Life regeneration +%.1f per second"),GetMoonlitRenewalRegeneration(Rank,Rarity));
    return TEXT("Improve this power.");
}
