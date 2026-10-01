#include "RoguePowerUpgrades.h"
#include "RogueDivinity.h"
#include "RogueNumberFormatting.h"

namespace RoguePowerUpgrades
{
FName MakeId(FName Parent,const TCHAR* Key)
{return FName(*(TEXT("PowerUpgrade.")+Parent.ToString()+TEXT(".")+Key));}

const TArray<FDefinition>& GetDefinitions()
{
    static const TArray<FDefinition> Definitions=[]
    {
        TArray<FDefinition> Result;
        // Two missing families per parent, alongside its saved specialization
        // branch and behavioral choices. Numerical tracks have no mastery gate,
        // no exclusions, three linear ranks, and use their own quality.
        const auto Add=[&](const TCHAR* Parent,const TCHAR* Key,const TCHAR* Name,const TCHAR* Description,
            const TCHAR* Stat,float Increment,const TCHAR* Label,const TCHAR* Source,bool Percent=true)
        {
            FDefinition D;D.Id=MakeId(Parent,Key);D.ParentId=Parent;D.Name=Name;D.Description=Description;D.Source=Source;
            D.Effects.Add({FName(Stat),Increment,Label,Percent});Result.Add(MoveTemp(D));
        };
        const auto Damage=[&](const TCHAR* Parent)
        {
            // The source Sharpness family supplies the effect shape; this pass uses
            // a stronger +30% Styx coefficient for ordinary investment. This is not
            // Lightning Intensity/Capacity with their drawbacks discarded.
            Add(Parent,TEXT("Strength"),TEXT("Strength"),TEXT("Increase this power's damage."),TEXT("DamagePercent"),.30f,TEXT("Power damage"),TEXT("https://hot.fandom.com/wiki/Phantom_Needles"));
        };
        const auto Flat=[&](const TCHAR* Parent,float Increment,const TCHAR* Source)
        {Add(Parent,TEXT("Force"),TEXT("Force"),TEXT("Add damage to this power's direct hits."),TEXT("DamageFlat"),Increment,TEXT("Direct hit damage"),Source,false);};
        const auto Delivery=[&](const TCHAR* Parent,const TCHAR* Stat,float Increment,const TCHAR* Name,const TCHAR* Label,const TCHAR* Description)
        {Add(Parent,Stat,Name,Description,Stat,Increment,Label,TEXT("Styx delivery adaptation; no source rank doubling"));};
        const auto Cadence=[&](const TCHAR* Parent,bool Summon=false)
        {Delivery(Parent,TEXT("Cadence"),.15f,TEXT("Swiftness"),Summon?TEXT("Summon attack speed"):TEXT("Power attack speed"),Summon?TEXT("This power's summons attack more often."):TEXT("This power attacks more often."));};
        const auto Area=[&](const TCHAR* Parent,float Increment=.20f)
        {Delivery(Parent,TEXT("Area"),Increment,TEXT("Reach"),TEXT("Power size and reach"),TEXT("Increase this power's size and reach."));};
        const auto Speed=[&](const TCHAR* Parent)
        {Delivery(Parent,TEXT("Speed"),.25f,TEXT("Momentum"),TEXT("Travel speed"),TEXT("This power reaches its destination sooner."));};
        Delivery(TEXT("Thunderbolt"),TEXT("Range"),.20f,TEXT("Far Thunder"),TEXT("Strike targeting range"),TEXT("Thunderbolt can choose more distant enemies."));Cadence(TEXT("Thunderbolt"));
        Flat(TEXT("StaticField"),10.f,TEXT("https://hot.fandom.com/wiki/Kugelblitz"));Speed(TEXT("StaticField"));
        Result[Result.Num()-2].Description=TEXT("Add damage to each storm-core pulse.");Result[Result.Num()-2].Effects[0].Label=TEXT("Pulse damage");
        Damage(TEXT("IonSparks"));Speed(TEXT("IonSparks"));
        Delivery(TEXT("OlympianTempest"),TEXT("Range"),.20f,TEXT("Storm Reach"),TEXT("Storm targeting range"),TEXT("Storm strikes can choose more distant enemies."));Cadence(TEXT("OlympianTempest"));
        Damage(TEXT("BloodNova"));Area(TEXT("BloodNova"),.10f);
        Damage(TEXT("WrathOfAres"));Area(TEXT("WrathOfAres"));
        Damage(TEXT("FrostNova"));Cadence(TEXT("FrostNova"));
        Add(TEXT("EternalWinter"),TEXT("Ice"),TEXT("Heavy Hail"),TEXT("Increase the damage of the hail release."),TEXT("DamagePercent"),.30f,TEXT("Hail damage"),TEXT("https://hot.fandom.com/wiki/Hailstorm"));Cadence(TEXT("EternalWinter"));
        const auto Agony=[&](const TCHAR* Parent)
        {
            Add(Parent,TEXT("Agony"),TEXT("Relentless Wave"),TEXT("Release waves more often, with less direct damage per hit."),TEXT("Cadence"),.20f,TEXT("Power attack speed"),TEXT("https://hot.fandom.com/wiki/Dragon%27s_Breath"));
            Result.Last().Effects.Add({TEXT("DamageFlat"),-20.f,TEXT("Direct hit damage"),false});Result.Last().MaxRank=2;
        };
        Agony(TEXT("TidalWave"));Speed(TEXT("TidalWave"));
        Damage(TEXT("Undertow"));Area(TEXT("Undertow"));
        Flat(TEXT("Riptide"),10.f,TEXT("https://hot.fandom.com/wiki/Trait#Transfixion"));
        Result.Last().Description=TEXT("Riptide hits harder and travels farther.");Result.Last().Effects.Add({TEXT("Range"),.20f,TEXT("Lance reach"),true});Speed(TEXT("Riptide"));
        Damage(TEXT("Deluge"));Area(TEXT("Deluge"));
        Damage(TEXT("Retaliation"));Area(TEXT("Retaliation"));
        Flat(TEXT("SacredGround"),600.f,TEXT("https://hot.fandom.com/wiki/Radiant_Aura"));
        Result.Last().Description=TEXT("Increase the total damage shared among enemies in each sanctuary pulse.");Result.Last().Effects[0].Label=TEXT("Shared pulse damage");Area(TEXT("SacredGround"),.10f);
        Area(TEXT("DivineReprisal"),.10f);Speed(TEXT("DivineReprisal"));
        Damage(TEXT("UnbrokenOath"));Area(TEXT("UnbrokenOath"));
        Flat(TEXT("WildHunt"),10.f,TEXT("https://hot.fandom.com/wiki/Phantom_Needles"));Speed(TEXT("WildHunt"));
        for(const TCHAR* Parent:{TEXT("AsphodelLegion"),TEXT("ShadesOfStyx"),TEXT("OssuaryArchers"),TEXT("GraveCaptain"),
            TEXT("SoulHarvest"),TEXT("ArmyOfForgotten"),TEXT("ProcessionOfStyx"),TEXT("AlphaPack")})
        {
            Damage(Parent);Result.Last().Description=TEXT("Increase the damage of this power's summons.");Result.Last().Effects[0].Label=TEXT("Summon damage");
            Result.Last().Source=TEXT("https://hot.fandom.com/wiki/Spirit_Warrior");Cadence(Parent,true);
        }
        Damage(TEXT("FuneralRites"));Area(TEXT("FuneralRites"));
        Add(TEXT("StolenTime"),TEXT("Blast"),TEXT("Rift Force"),TEXT("Increase rift detonation damage."),TEXT("DamagePercent"),.30f,TEXT("Rift damage"),TEXT("https://hot.fandom.com/wiki/Arcane_Rift"));Area(TEXT("StolenTime"));
        Damage(TEXT("Thornlash"));Delivery(TEXT("Thornlash"),TEXT("Speed"),.30f,TEXT("Quickening Vines"),TEXT("Vine growth speed"),TEXT("Vines reach their targets sooner."));
        Damage(TEXT("BirdSwarm"));Cadence(TEXT("BirdSwarm"));
        Flat(TEXT("StoneWard"),5.f,TEXT("https://hot.fandom.com/wiki/Astronomer%27s_Orbs"));
        Delivery(TEXT("StoneWard"),TEXT("Speed"),.25f,TEXT("Stone Orbit"),TEXT("Orbit speed"),TEXT("Your stones orbit more quickly."));
        Agony(TEXT("EmberFan"));Speed(TEXT("EmberFan"));
        Damage(TEXT("CinderTrail"));Delivery(TEXT("CinderTrail"),TEXT("Duration"),.20f,TEXT("Lasting Embers"),TEXT("Patch lifetime"),TEXT("Trail patches burn longer. Overlapping patches share one damage interval."));
        Damage(TEXT("FaultLine"));Speed(TEXT("FaultLine"));
        Damage(TEXT("GraniteRing"));Speed(TEXT("GraniteRing"));
        Add(TEXT("MoonScythe"),TEXT("Big"),TEXT("Full Moon"),TEXT("Larger crescents deal more damage."),TEXT("DamagePercent"),.25f,TEXT("Crescent damage"),TEXT("https://hot.fandom.com/wiki/Ring_Blades"));
        Result.Last().Effects.Add({TEXT("Area"),.15f,TEXT("Blade size and reach"),true});Speed(TEXT("MoonScythe"));
        Damage(TEXT("PestilentBloom"));Delivery(TEXT("PestilentBloom"),TEXT("GrowthSpeed"),.35f,TEXT("Early Blossom"),TEXT("Bloom growth speed"),TEXT("Planted blooms grow to their mature radius sooner."));
        Damage(TEXT("FrozenSpikes"));Delivery(TEXT("FrozenSpikes"),TEXT("Range"),.20f,TEXT("Ice Advance"),TEXT("Eruption reach"),TEXT("The sequence of ice eruptions reaches farther."));
        Damage(TEXT("SearingBrand"));Delivery(TEXT("SearingBrand"),TEXT("HeatGrowth"),.30f,TEXT("Gathering Heat"),TEXT("Heat growth speed"),TEXT("After Searing Brand is ready, its stored heat builds more quickly. Maximum stored heat stays the same."));
        return Result;
    }();
    return Definitions;
}

const FDefinition* Find(FName Id)
{
    static const TMap<FName,int32> Indices=[]
    {TMap<FName,int32> R;const auto& D=GetDefinitions();for(int32 I=0;I<D.Num();++I)R.Add(D[I].Id,I);return R;}();
    const int32* I=Indices.Find(Id);return I?&GetDefinitions()[*I]:nullptr;
}

float Value(const FDefinition& D,FName Stat,int32 Rank,ERogueRarity Rarity)
{
    float Result=0.f;
    for(const auto& Effect:D.Effects)if(Effect.Stat==Stat)Result+=Effect.CommonIncrement*FMath::Clamp(Rank,0,D.MaxRank)*URogueDivinity::QualityMultiplier(Rarity);
    return Result;
}
FString Describe(FName Id,int32 Rank,ERogueRarity Rarity)
{
    const auto* D=Find(Id);if(!D)return FString();if(Rank<=0)return TEXT("Not learned");
    FString Result;
    for(const auto& Effect:D->Effects)
    {
        if(!Result.IsEmpty())Result+=TEXT("\n");
        Result+=Effect.Label+TEXT(" ")+RogueNumberFormatting::SignedWhole(Value(*D,Effect.Stat,Rank,Rarity)*(Effect.bPercent?100.f:1.f))+(Effect.bPercent?TEXT("%"):TEXT(""));
    }
    return Result;
}

const TArray<FBaseline>& GetBaselines()
{
    static const TArray<FBaseline> Baselines=[]
    {
        TArray<FBaseline> R;
        const auto Add=[&](const TCHAR* Parent,float Damage,float Constant,float Coefficient,const TCHAR* Unit,const TCHAR* Source,const TCHAR* Note=TEXT(""))
        {R.Add({FName(Parent),Damage,Constant,Coefficient,Unit,Source,Note});};
        Add(TEXT("Thunderbolt"),300,30,20,TEXT("strike"),TEXT("https://hot.fandom.com/wiki/Lightning_Strikes"));
        Add(TEXT("StaticField"),20,14,12,TEXT("storm-core pulse"),TEXT("https://hot.fandom.com/wiki/Kugelblitz"),TEXT("No free contact component; ordinary +10 is explicitly assigned to the pulse."));
        Add(TEXT("IonSparks"),0,0,.25f,TEXT("fraction of captured critical basic hit"),TEXT("Retained Styx formula"));
        Add(TEXT("OlympianTempest"),300,110,0,TEXT("storm strike"),TEXT("https://hot.fandom.com/wiki/Lightning_Strikes"));
        Add(TEXT("BloodNova"),0,18,18,TEXT("direct pulse; bleed separate"),TEXT("Retained Styx formula"));
        Add(TEXT("WrathOfAres"),0,35,0,TEXT("explosion"),TEXT("Retained Styx formula"));
        Add(TEXT("FrostNova"),0,15.3f,11.05f,TEXT("pulse"),TEXT("Retained Styx formula including 0.85 factor"));
        Add(TEXT("EternalWinter"),500,95,0,TEXT("shared hail-release budget"),TEXT("https://hot.fandom.com/wiki/Hailstorm"),TEXT("Styx charge model authored separately; wiki charge relation unresolved."));
        Add(TEXT("TidalWave"),100,18,18,TEXT("eligible target across one wave"),TEXT("https://hot.fandom.com/wiki/Dragon%27s_Breath"));
        Add(TEXT("Undertow"),0,0,10.2f,TEXT("pulse"),TEXT("Retained Styx formula including 0.85 factor"));
        Add(TEXT("Riptide"),100,0,22,TEXT("first lance hit"),TEXT("https://hot.fandom.com/wiki/Transfixion"));
        Add(TEXT("Deluge"),150,105,0,TEXT("rain landing"),TEXT("https://hot.fandom.com/wiki/Meteor_Strike"));
        Add(TEXT("Retaliation"),0,0,22,TEXT("counterstrike"),TEXT("Retained Styx formula"),TEXT("Spectral Fists base tables disagree (230/250)."));
        Add(TEXT("SacredGround"),3000,0,18,TEXT("pulse budget shared among eligible targets"),TEXT("https://hot.fandom.com/wiki/Radiant_Aura"));
        Add(TEXT("DivineReprisal"),100,0,20,TEXT("one bolt's hit budget"),TEXT("https://hot.fandom.com/wiki/Arcane_Splinters"));
        Add(TEXT("UnbrokenOath"),0,80,0,TEXT("protective burst"),TEXT("Retained Styx formula"));
        Add(TEXT("WildHunt"),50,1,0,TEXT("original arrow"),TEXT("https://hot.fandom.com/wiki/Phantom_Needles"));
        Add(TEXT("AsphodelLegion"),0,1,.20f,TEXT("summon attack; multiply by 10 + 0.45 hero level"),TEXT("Retained Styx summon formula"));
        Add(TEXT("ShadesOfStyx"),0,.8f,.15f,TEXT("summon attack; multiply by 10 + 0.45 hero level"),TEXT("Retained Styx summon formula"));
        Add(TEXT("OssuaryArchers"),0,1,.20f,TEXT("summon arrow; multiply by 10 + 0.45 hero level"),TEXT("Retained Styx summon formula"));
        Add(TEXT("GraveCaptain"),0,1.8f,.4f,TEXT("summon sweep; multiply by 10 + 0.45 hero level"),TEXT("Retained Styx summon formula"));
        Add(TEXT("SoulHarvest"),0,1,.1f,TEXT("summon attack; multiply by 10 + 0.45 hero level"),TEXT("Retained Styx summon formula"));
        Add(TEXT("FuneralRites"),0,0,14,TEXT("blast; multiply by 1 + 0.015 hero level"),TEXT("Retained Styx formula"));
        Add(TEXT("ArmyOfForgotten"),0,1.7f,0,TEXT("summon attack; multiply by 10 + 0.45 hero level"),TEXT("Retained Styx summon formula"));
        Add(TEXT("ProcessionOfStyx"),0,1.4f,0,TEXT("summon attack; multiply by (10 + 0.45 hero level) and 1.15 ghost benefit"),TEXT("Retained Styx summon formula"));
        Add(TEXT("StolenTime"),100,55,0,TEXT("timed rift; contact uses authored 2x alternative"),TEXT("https://hot.fandom.com/wiki/Arcane_Rift"));
        Add(TEXT("AlphaPack"),0,1,.20f,TEXT("wolf bite; multiply by 10 + 0.45 hero level"),TEXT("Retained Styx summon formula"));
        Add(TEXT("Thornlash"),0,16,14,TEXT("full-strength vine hit"),TEXT("Retained Styx formula"));
        Add(TEXT("BirdSwarm"),0,4,4,TEXT("flock pulse"),TEXT("Retained Styx formula"));
        Add(TEXT("StoneWard"),25,12,10,TEXT("rock contact"),TEXT("https://hot.fandom.com/wiki/Astronomer%27s_Orbs"));
        Add(TEXT("EmberFan"),100,18,14,TEXT("eligible target across one fire front"),TEXT("https://hot.fandom.com/wiki/Dragon%27s_Breath"));
        Add(TEXT("CinderTrail"),0,4,4,TEXT("shared trail damage tick"),TEXT("Retained Styx formula"));
        Add(TEXT("FaultLine"),0,24,18,TEXT("eligible target per fissure pass"),TEXT("Retained Styx formula"));
        Add(TEXT("GraniteRing"),0,24,16,TEXT("eligible target per expanding pass"),TEXT("Retained Styx formula"));
        Add(TEXT("MoonScythe"),100,22,17,TEXT("outgoing blade hit before Twin Moons"),TEXT("https://hot.fandom.com/wiki/Ring_Blades"));
        Add(TEXT("PestilentBloom"),0,5,4,TEXT("living bloom tick; Decay separate"),TEXT("Retained Styx formula"),TEXT("Undergrowth has no verified raw base table."));
        Add(TEXT("FrozenSpikes"),100,22,18,TEXT("eligible enemy across one eruption sequence"),TEXT("https://hot.fandom.com/wiki/Frost_Avalanche"));
        Add(TEXT("SearingBrand"),200,12,14,TEXT("direct strike before capped heat payoff"),TEXT("https://hot.fandom.com/wiki/Flame_Strike"));
        return R;
    }();
    return Baselines;
}
const FBaseline* FindBaseline(FName Parent)
{return GetBaselines().FindByPredicate([&](const FBaseline& B){return B.ParentId==Parent;});}
float RankGrowth(FName Parent,int32 Rank)
{
    const auto* B=FindBaseline(Parent);if(!B||Rank<=0)return 0.f;
    const float Denominator=B->LegacyConstant+B->LegacyRankCoefficient;
    return Denominator>0.f?(B->LegacyConstant+B->LegacyRankCoefficient*Rank)/Denominator:1.f;
}
float BaseDamage(FName Parent,int32 Rank,ERogueRarity Rarity,float CommonRankGrowth)
{
    const auto* B=FindBaseline(Parent);
    return B&&B->SourceDamage>0.f&&Rank>0?B->SourceDamage*FMath::Max(0.f,CommonRankGrowth)*URogueDivinity::QualityMultiplier(Rarity):0.f;
}
}

float URogueDivinity::GetPowerUpgradeValue(FName Parent,FName Stat) const
{
    if(GetRank(Parent)<=0)return 0.f;
    static const TMap<FName,TArray<int32>> ParentIndices=[]
    {
        TMap<FName,TArray<int32>> Result;const auto& D=RoguePowerUpgrades::GetDefinitions();
        for(int32 I=0;I<D.Num();++I)Result.FindOrAdd(D[I].ParentId).Add(I);return Result;
    }();
    const auto* Indices=ParentIndices.Find(Parent);if(!Indices)return 0.f;
    float Result=0.f;
    for(int32 I:*Indices)
    {const auto& D=RoguePowerUpgrades::GetDefinitions()[I];Result+=RoguePowerUpgrades::Value(D,Stat,GetRank(D.Id),GetRarity(D.Id));}
    return Result;
}
float URogueDivinity::GetPowerBaseDamage(FName Parent,float LegacyCommonRankGrowth) const
{return GetPowerBaseDamageAt(Parent,GetRank(Parent),GetRarity(Parent),LegacyCommonRankGrowth);}
float URogueDivinity::GetPowerBaseDamageAt(FName Parent,int32 Rank,ERogueRarity Rarity,float LegacyCommonRankGrowth) const
{
    const float Base=RoguePowerUpgrades::BaseDamage(Parent,Rank,Rarity,LegacyCommonRankGrowth);
    return Base>0.f?Base+GetPowerUpgradeValue(Parent,TEXT("DamageFlat")):0.f;
}
