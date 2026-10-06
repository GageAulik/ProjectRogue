#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueQuests.h"
#include "RogueRunReport.h"
#include "RoguePowerEvolution.h"
#include "RoguePowerUpgrades.h"
#include "RoguePassageBalance.h"

namespace
{
bool In(FName Id,std::initializer_list<const TCHAR*> Names)
{
    for(const TCHAR* Name:Names)if(Id==FName(Name))return true;
    return false;
}
FName ChildId(const TCHAR* Prefix,FName Parent){return FName(*(FString(Prefix)+Parent.ToString()));}
bool IsSummonFormationPower(FName Id)
{
    return In(Id,{TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),
        TEXT("SoulHarvest"),TEXT("ArmyOfForgotten"),TEXT("ProcessionOfStyx"),TEXT("AlphaPack")});
}
}

FName URogueDivinity::GetWeaponPowerId(ERogueWeapon Weapon){return URogueRunReport::WeaponSource(Weapon);}
FString URogueDivinity::GetWeaponPowerName(ERogueWeapon Weapon)
{
    switch(Weapon)
    {
    case ERogueWeapon::Bow:return TEXT("Shoot Arrow");
    case ERogueWeapon::Staff:return TEXT("Staff Bolt");
    case ERogueWeapon::Sword:return TEXT("Sword Slash");
    default:return TEXT("Spear Thrust");
    }
}
FName URogueDivinity::GetPowerParent(FName Id)
{
    if(const auto* Upgrade=RoguePowerUpgrades::Find(Id))return Upgrade->ParentId;
    if(const auto* Evolution=RoguePowerEvolution::Find(Id))return Evolution->ParentId;
    const FString Name=Id.ToString();
    for(const TCHAR* Prefix:{TEXT("PowerMight."),TEXT("PowerReach.")})
        if(Name.StartsWith(Prefix))return FName(*Name.RightChop(FCString::Strlen(Prefix)));
    if(Name.StartsWith(TEXT("Bow.")))return GetWeaponPowerId(ERogueWeapon::Bow);
    if(Name.StartsWith(TEXT("Spear.")))return GetWeaponPowerId(ERogueWeapon::Spear);
    if(Name.StartsWith(TEXT("Staff.")))return GetWeaponPowerId(ERogueWeapon::Staff);
    if(Name.StartsWith(TEXT("Sword.")))return GetWeaponPowerId(ERogueWeapon::Sword);
    if(In(Id,{TEXT("Stormchain"),TEXT("HighVoltage")}))return TEXT("Thunderbolt");
    if(Id==TEXT("DeepFreeze"))return TEXT("FrostNova");
    if(Id==TEXT("LivingStone"))return TEXT("StoneWard");
    return NAME_None;
}
ERoguePowerCategory URogueDivinity::GetCategory(FName Id)
{
    const FString Name=Id.ToString();
    if(Name.StartsWith(TEXT("Bow."))||Name.StartsWith(TEXT("Spear."))||Name.StartsWith(TEXT("Staff."))||Name.StartsWith(TEXT("Sword.")))return ERoguePowerCategory::WeaponUpgrade;
    if(!GetPowerParent(Id).IsNone())return ERoguePowerCategory::PowerUpgrade;
    // Independent attacks consume a slot regardless of their trigger. Pure buffs,
    // defenses and weapon modifiers remain passives with their own rank caps.
    if(In(Id,{TEXT("Thunderbolt"),TEXT("StaticField"),TEXT("IonSparks"),TEXT("OlympianTempest"),
        TEXT("BloodNova"),TEXT("WrathOfAres"),TEXT("FrostNova"),TEXT("EternalWinter"),
        TEXT("TidalWave"),TEXT("Undertow"),TEXT("Riptide"),TEXT("Deluge"),TEXT("Retaliation"),
        TEXT("SacredGround"),TEXT("DivineReprisal"),TEXT("UnbrokenOath"),TEXT("WildHunt"),
        TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),
        TEXT("SoulHarvest"),TEXT("FuneralRites"),TEXT("ArmyOfForgotten"),TEXT("ProcessionOfStyx"),TEXT("StolenTime"),
        TEXT("AlphaPack"),TEXT("Thornlash"),TEXT("BirdSwarm"),TEXT("StoneWard"),
        TEXT("EmberFan"),TEXT("CinderTrail"),TEXT("FaultLine"),TEXT("GraniteRing"),TEXT("MoonScythe"),
        TEXT("PestilentBloom"),TEXT("FrozenSpikes"),TEXT("SearingBrand")}))return ERoguePowerCategory::Power;
    return ERoguePowerCategory::Passive;
}
FString URogueDivinity::GetCategoryName(FName Id)
{
    if(GetPowerParent(Id)==TEXT("GlacialTrail"))return TEXT("Passive Upgrade");
    switch(GetCategory(Id))
    {
    case ERoguePowerCategory::Power:return TEXT("Power");
    case ERoguePowerCategory::PowerUpgrade:return TEXT("Power Upgrade");
    case ERoguePowerCategory::WeaponUpgrade:return TEXT("Weapon Upgrade");
    default:return TEXT("Passive");
    }
}
TArray<FName> URogueDivinity::GetAcquiredPowerIds() const
{
    TArray<FName> Result;
    for(const auto& D:GetDefinitions())if(GetCategory(D.Id)==ERoguePowerCategory::Power&&GetRank(D.Id)>0)Result.Add(D.Id);
    return Result;
}
int32 URogueDivinity::GetAcquiredPowerCount() const{return GetAcquiredPowerIds().Num();}
FName URogueDivinity::GetMasteryRequirement(FName Id)
{
    const FString Name=Id.ToString();
    if(Name.StartsWith(TEXT("PowerMight.")))return RogueQuests::MasteryQuestId(GetPowerParent(Id),1);
    if(Name.StartsWith(TEXT("PowerReach.")))return RogueQuests::MasteryQuestId(GetPowerParent(Id),2);
    if(In(Id,{TEXT("Bow.TwinShot"),TEXT("Spear.Impale"),TEXT("Staff.Resonance"),TEXT("Sword.MoonDance")}))
        return RogueQuests::MasteryQuestId(GetPowerParent(Id),1);
    return NAME_None;
}
bool URogueDivinity::IsUpgradeEligible(FName Id) const
{
    if(!Mode||!Mode->Hero)return false;
    if(Id==TEXT("SilverVolley")&&Mode->Hero->HasKeystone(TEXT("Atalanta.HeavyDraw")))return false;
    const auto Category=GetCategory(Id);
    const FName Parent=GetPowerParent(Id);
    if(Category==ERoguePowerCategory::WeaponUpgrade&&Parent!=GetWeaponPowerId(Mode->Hero->GetActiveWeapon()))return false;
    if(Category==ERoguePowerCategory::PowerUpgrade&&GetRank(Parent)<=0)return false;
    // Behavioral choices are complete when learned. Their fixed mechanics do
    // not improve with rarity, so never offer an empty rarity promotion.
    if(RoguePowerEvolution::Find(Id)&&!GetDefinitions()[FindPower(Id)].bRepeatable&&GetRank(Id)>0)return false;
    float RepeatPeriod=MAX_flt;
    if(Parent==TEXT("EmberFan"))RepeatPeriod=3.8f;
    else if(Parent==TEXT("BloodNova"))RepeatPeriod=5.f;
    else if(Parent==TEXT("FrostNova"))RepeatPeriod=4.5f;
    else if(Parent==TEXT("FrozenSpikes"))RepeatPeriod=4.2f;
    if(RepeatPeriod<MAX_flt)RepeatPeriod=GetPowerInterval(Parent,RepeatPeriod);
    if(!RoguePowerEvolution::MeetsCapabilities(Id,[this](FName Power){return GetRank(Power);},RepeatPeriod))return false;
    const FName Mastery=GetMasteryRequirement(Id);
    if(!Mastery.IsNone()&&(!Mode->Progression||!RogueQuests::IsCompleted(Mode->Progression->GetQuestState(),Mastery)))return false;
    const FString Name=Id.ToString();
    if(Name.StartsWith(TEXT("PowerMight."))||Name.StartsWith(TEXT("PowerReach.")))
    {
        const int32 ParentIndex=FindPower(Parent);
        if(Mode->Level<8||!GetDefinitions().IsValidIndex(ParentIndex)||GetRank(Parent)<FMath::Min(2,GetDefinitions()[ParentIndex].MaxRank))return false;
        const FName Other=ChildId(Name.StartsWith(TEXT("PowerMight."))?TEXT("PowerReach."):TEXT("PowerMight."),Parent);
        if(GetRank(Other)>0)return false;
    }
    if(!Mastery.IsNone()&&Category==ERoguePowerCategory::WeaponUpgrade&&Mode->Level<8)return false;
    return true;
}
float URogueDivinity::GetPowerDamageMultiplier(FName Id) const
{
    const float TalentBonus=Mode&&Mode->Hero&&GetCategory(Id)==ERoguePowerCategory::Power&&!IsSummonFormationPower(Id)?Mode->Hero->Stats.IndependentPowerDamageBonus:0.f;
    return RoguePassageBalance::FamilyDamage(Id)*(GetCategory(Id)==ERoguePowerCategory::Power?1.5f:1.f)*RoguePowerEvolution::Specialization(Id,GetValue(ChildId(TEXT("PowerMight."),Id)),GetValue(ChildId(TEXT("PowerReach."),Id))).Damage*(1.f+GetPowerUpgradeValue(Id,TEXT("DamagePercent")))*(1.f+FMath::Max(0.f,TalentBonus));
}
float URogueDivinity::GetSummonPowerDamageMultiplier(FName Id) const
{
    return (GetCategory(Id)==ERoguePowerCategory::Power?1.5f:1.f)*RoguePowerEvolution::Specialization(Id,GetValue(ChildId(TEXT("PowerMight."),Id)),GetValue(ChildId(TEXT("PowerReach."),Id))).Damage*(1.f+GetPowerUpgradeValue(Id,TEXT("DamagePercent")));
}
float URogueDivinity::GetPowerAreaMultiplier(FName Id) const
{
    return RoguePowerEvolution::Specialization(Id,GetValue(ChildId(TEXT("PowerMight."),Id)),GetValue(ChildId(TEXT("PowerReach."),Id))).Area*(1.f+GetPowerUpgradeValue(Id,TEXT("Area")));
}
float URogueDivinity::GetPowerTempoMultiplier(FName Id) const
{
    return GetPowerTempoMultiplierAt(Id,NAME_None,0,ERogueRarity::Common);
}
FString URogueDivinity::GetRequirementText(int32 Index) const
{
    if(!GetDefinitions().IsValidIndex(Index))return FString();
    const FName Id=GetDefinitions()[Index].Id;const FName Parent=GetPowerParent(Id);
    FString Result=GetCategoryName(Id);
    if(GetCategory(Id)==ERoguePowerCategory::Power)Result+=FString::Printf(TEXT(" / Powers %d/%d"),GetAcquiredPowerCount(),MaximumAcquiredPowers);
    if(!Parent.IsNone())
    {
        const int32 ParentIndex=FindPower(Parent);
        Result+=TEXT(" / ")+(ParentIndex>=0?GetDefinitions()[ParentIndex].Name:Mode&&Mode->Hero?GetWeaponPowerName(Mode->Hero->GetActiveWeapon()):TEXT("Weapon Power"));
    }
    if(RoguePowerEvolution::Find(Id))Result+=GetDefinitions()[Index].bRepeatable?
        TEXT("\nRequires the parent power. Each rank adds one crescent; rarity does not change the count."):
        TEXT("\nRequires the parent power. Learn once; rarity does not change this effect.");
    if(RoguePowerUpgrades::Find(Id))Result+=TEXT("\nRequires the parent power. Ranks and this upgrade's rarity improve its listed effects.");
    const FString Capability=RoguePowerEvolution::CapabilityRequirementText(Id);
    if(!Capability.IsEmpty())Result+=TEXT("\n")+Capability;
    const FName Mastery=GetMasteryRequirement(Id);
    if(!Mastery.IsNone())
    {
        const bool bExpanded=Id.ToString().StartsWith(TEXT("PowerReach."));
        Result+=bExpanded?TEXT("\nUnlocked by Mastery II."):TEXT("\nUnlocked by Mastery I.");
        if(GetCategory(Id)==ERoguePowerCategory::WeaponUpgrade)Result+=TEXT(" Available at run level 8.");
        else
        {
            const int32 ParentIndex=FindPower(Parent);
            Result+=FString::Printf(TEXT(" Requires parent Rank %d and run level 8. Choose one specialization."),GetDefinitions().IsValidIndex(ParentIndex)?FMath::Min(2,GetDefinitions()[ParentIndex].MaxRank):2);
        }
    }
    return Result;
}
FString URogueDivinity::DescribeWeaponPower() const
{
    if(!Mode||!Mode->Hero)return FString();
    FString Result=GetWeaponPowerName(Mode->Hero->GetActiveWeapon())+TEXT("\nFree Weapon Power / Does not use a power slot.\n")+Mode->Hero->GetPrimaryAttackDescription();
    for(const auto& D:GetDefinitions())if(GetCategory(D.Id)==ERoguePowerCategory::WeaponUpgrade&&GetPowerParent(D.Id)==GetWeaponPowerId(Mode->Hero->GetActiveWeapon())&&GetRank(D.Id)>0)
        Result+=FString::Printf(TEXT("\n%s %d/%d"),*D.Name,GetRank(D.Id),D.MaxRank);
    return Result;
}
