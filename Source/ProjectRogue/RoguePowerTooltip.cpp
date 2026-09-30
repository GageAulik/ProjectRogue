#include "RoguePowerTooltip.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueCombatTypes.h"
#include "RogueDamage.h"

FString FRoguePowerTooltipContent::SearchableText() const
{
    FString Text=Title+TEXT("\n")+Metadata;
    for(const auto& Section:Sections)Text+=TEXT("\n")+Section.Heading+TEXT("\n")+Section.Detail;
    return Text;
}

FRoguePowerTooltipContent RoguePowerTooltip::Describe(const ARogueGameMode* Game,FName Id)
{
    FRoguePowerTooltipContent Result;
    if(!Game||!Game->Divinity)return Result;
    const auto* Powers=Game->Divinity.Get();
    const auto& Definitions=URogueDivinity::GetDefinitions();
    const auto Metadata=[&](int32 Index)
    {
        const auto& Definition=Definitions[Index];
        const FString Rank=Definition.bRepeatable?FString::Printf(TEXT("Rank %d"),Powers->GetRank(Definition.Id)):
            FString::Printf(TEXT("Rank %d of %d"),Powers->GetRank(Definition.Id),Definition.MaxRank);
        return FString::Printf(TEXT("%s / %s / %s"),*URogueDivinity::GetCategoryName(Definition.Id),
            *URogueProgression::RarityName(Powers->GetRarity(Definition.Id)),*Rank);
    };
    const auto AddOwned=[&](int32 Index)
    {
        const auto& Definition=Definitions[Index];
        Result.Sections.Add({Definition.Name,Metadata(Index)+TEXT("\n")+Powers->DescribePower(Index)});
    };
    const ERogueWeapon Weapon=Game->Progression?Game->Progression->GetPrimaryWeapon():ERogueWeapon::Spear;
    if(Id==URogueDivinity::GetWeaponPowerId(Weapon))
    {
        Result.Title=URogueDivinity::GetWeaponPowerName(Weapon);
        Result.Metadata=TEXT("Free weapon power / Does not use a power slot");
        if(const auto* Hero=Game->Hero.Get())
        {
            Result.Sections.Add({TEXT("Current basic attack"),Hero->GetPrimaryAttackDescription()});
            const FRogueStats Stats=Hero->GetCombatStats();FRogueProjectileOptions Options;Powers->ConfigurePrimaryProjectile(Options);
            const auto Type=Options.bOverrideDamageType?Options.DamageType:RogueDamage::TypeForSource(Id,Weapon==ERogueWeapon::Staff?ERogueDamageType::Magic:ERogueDamageType::Physical);
            const float Damage=Stats.Damage*Options.DamageMultiplier*FMath::Max(0.f,1.f+Stats.DamageTypeBonuses.Get(Type));
            Result.Sections.Add({TEXT("Current values"),FString::Printf(TEXT("%.0f %s damage before enemy defenses.\nTime between attacks %.2fs.\nCritical hit chance %.0f%% / Critical hit damage %.0f%%."),Damage,*RogueDamage::TypeName(Type),Stats.AttackInterval,Stats.CritChance*100.f,Stats.CritMultiplier*100.f)});
        }
        for(int32 I=0;I<Definitions.Num();++I)
            if(Powers->GetRank(Definitions[I].Id)>0&&URogueDivinity::GetPowerParent(Definitions[I].Id)==Id)AddOwned(I);
        return Result;
    }
    if(Id==TEXT("Overview.Passives")||Id==TEXT("Overview.WeaponUpgrades"))
    {
        const bool bPassives=Id==TEXT("Overview.Passives");int32 Count=0;
        for(int32 I=0;I<Definitions.Num();++I)
        {
            if(Powers->GetRank(Definitions[I].Id)<=0)continue;
            const auto Category=URogueDivinity::GetCategory(Definitions[I].Id);
            const FName Parent=URogueDivinity::GetPowerParent(Definitions[I].Id);
            const bool bPassiveChild=bPassives&&!Parent.IsNone()&&Powers->GetRank(Parent)>0&&URogueDivinity::GetCategory(Parent)==ERoguePowerCategory::Passive;
            if(Category==(bPassives?ERoguePowerCategory::Passive:ERoguePowerCategory::WeaponUpgrade))
            {AddOwned(I);++Count;}
            else if(bPassiveChild)AddOwned(I);
        }
        Result.Title=bPassives?TEXT("Passives"):TEXT("Weapon Upgrades");
        Result.Metadata=FString::Printf(TEXT("%d learned / %s"),Count,bPassives?TEXT("No passive slot limit"):TEXT("Improve your free weapon power"));
        if(Count==0)Result.Sections.Add({TEXT("No choices learned yet"),TEXT("The next level may offer a new path.")});
        return Result;
    }
    const int32 Index=URogueDivinity::FindPower(Id);
    if(!Definitions.IsValidIndex(Index)||Powers->GetRank(Id)<=0)return Result;
    Result.Title=Definitions[Index].Name;Result.Metadata=Metadata(Index);
    const FString Evolution=Powers->GetEvolutionProgressText(Id);
    if(!Evolution.IsEmpty())Result.Sections.Add({TEXT("Evolution"),Evolution+TEXT("\nKeeps your learned upgrades.")});
    Result.Sections.Add({TEXT("Current effect"),Powers->DescribePower(Index)});
    for(int32 I=0;I<Definitions.Num();++I)
        if(Powers->GetRank(Definitions[I].Id)>0&&URogueDivinity::GetPowerParent(Definitions[I].Id)==Id)AddOwned(I);
    return Result;
}

FBox2D RoguePowerTooltip::Place(const FBox2D& Source,FVector2D Size,FVector2D View)
{
    constexpr float Margin=20.f,Gap=10.f;
    Size.X=FMath::Clamp(Size.X,1.,FMath::Max(1.,View.X-Margin*2));Size.Y=FMath::Clamp(Size.Y,1.,FMath::Max(1.,View.Y-Margin*2));
    float X=Source.Max.X+Gap;if(X+Size.X>View.X-Margin)X=Source.Min.X-Gap-Size.X;
    const FVector2D Origin(FMath::Clamp(double(X),double(Margin),View.X-Margin-Size.X),FMath::Clamp(Source.Min.Y,double(Margin),View.Y-Margin-Size.Y));
    return FBox2D(Origin,Origin+Size);
}
