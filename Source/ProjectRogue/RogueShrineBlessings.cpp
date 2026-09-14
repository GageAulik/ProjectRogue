#include "RogueExpedition.h"
#include "RogueShrineCatalog.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueObolLedger.h"

TArray<FRogueWorldChoice> URogueExpedition::GetShrineChoices(FIntPoint Key) const
{
    TArray<FRogueWorldChoice> Result;
    if(!Mode||!Mode->Hero) return Result;
    for(int32 Id:RogueShrines::Offerings(Key))
    {
        const auto* Gift=RogueShrines::Find(Id);if(!Gift) continue;
        FRogueWorldChoice Choice;
        Choice.ChoiceId=Id;Choice.Title=Gift->Name;Choice.Description=Gift->Description;Choice.SchoolIndex=Gift->SchoolIndex;
        Choice.DurationText=Gift->Duration>0?FString::Printf(TEXT("%.0fs / refreshes the same blessing"),Gift->Duration):TEXT("Immediate");
        const float HealthCost=FMath::CeilToFloat(Mode->Hero->Stats.MaxHealth*Gift->HealthCostFraction);
        if(HealthCost>0)
        {
            Choice.Description=FString::Printf(TEXT("-%.0f Life: %s"),HealthCost,*Gift->Description);
            Choice.CostText=TEXT("Must leave you alive.");
        }
        Choice.bAvailable=Mode->Hero->Health>HealthCost;
        if(Gift->Gift==ERogueShrineGift::DemeterMercy&&Mode->Hero->Health>=Mode->Hero->Stats.MaxHealth-.01f)
        {Choice.bAvailable=false;Choice.CostText=TEXT("Already at full health");}
        if(Gift->Gift==ERogueShrineGift::PoseidonGathering&&ExperienceRecords.IsEmpty()&&
            (!Mode->Obols||Mode->Obols->GetOutstandingAmount()==0))
        {Choice.bAvailable=false;Choice.CostText=TEXT("No lost XP or obol coins to gather");}
        Result.Add(MoveTemp(Choice));
    }
    return Result;
}

void URogueExpedition::ApplyShrineChoice(int32 ChoiceId)
{
    const auto* Gift=RogueShrines::Find(ChoiceId);
    if(!Mode||!Mode->Hero||!Gift) return;
    // Choose validates the health requirement and consumes the site first.
    // The retained health sacrifice is not a blockable hostile hit.
    Mode->Hero->Health-=FMath::CeilToFloat(Mode->Hero->Stats.MaxHealth*Gift->HealthCostFraction);
    if(Gift->Duration>0) Blessings.Add(ChoiceId,Gift->Duration);
    else if(Gift->Gift==ERogueShrineGift::DemeterMercy)
    {
        const float Before=Mode->Hero->Health;
        Mode->Hero->Health=FMath::Min(Mode->Hero->Stats.MaxHealth,Mode->Hero->Health+Mode->Hero->Stats.MaxHealth*.18f);
        URogueCombatTextSubsystem::AddHealing(Mode->Hero,Mode->Hero->GetActorLocation(),Mode->Hero->Health-Before);
    }
    else if(Gift->Gift==ERogueShrineGift::CharonTithe) Mode->SpawnObols(Mode->Hero->GetActorLocation()+FVector(65,0,0),22);
    else if(Gift->Gift==ERogueShrineGift::PoseidonGathering) ActivateMagnet();
    Mode->Hero->RefreshStats();
    Mode->Announce(Gift->Duration>0?FString::Printf(TEXT("%s / %.0f seconds"),*Gift->Name,Gift->Duration):Gift->Name+TEXT(" / offering received"),3.f);
}

float URogueExpedition::GetBlessingRemaining(int32 Id) const
{ const float* Time=Blessings.Find(Id);return Time?FMath::Max(0.f,*Time):0.f; }

float URogueExpedition::ModifyIncomingDamage(float Damage) const
{
    float Scale=1.f;
    if(GetBlessingRemaining(int32(ERogueShrineGift::AthenaAegis))>0) Scale*=.82f;
    if(GetBlessingRemaining(int32(ERogueShrineGift::StyxIronResolve))>0) Scale*=.70f;
    if(GetBlessingRemaining(int32(ERogueShrineGift::PersephoneShelter))>0) Scale*=1.08f;
    return FMath::Max(0.f,Damage)*Scale;
}

TArray<FString> URogueExpedition::GetBlessingDetails() const
{
    TArray<FString> Result;
    for(int32 Id=0;Id<RogueShrines::Catalog().Num();++Id)
        if(GetBlessingRemaining(Id)>0)
        {const auto& Gift=RogueShrines::Catalog()[Id];Result.Add(FString::Printf(TEXT("%s (%.0fs): %s"),*Gift.Name,GetBlessingRemaining(Id),*Gift.Description));}
    return Result;
}
