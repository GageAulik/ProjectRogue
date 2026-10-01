#include "RogueExpedition.h"
#include "RogueArena.h"
#include "RogueCausewayWorld.h"
#include "RogueGameMode.h"
#include "RogueHero.h"

int32 URogueExpedition::GetCausewayBrazierCount() const
{
    if(!Arena||!Arena->IsCausewayMap())return 0;
    int32 Count=0;for(const auto& Site:RogueCausewayWorld::Sites())
        if(Site.Kind==ERogueWorldSite::MemorialBrazier&&UsedSites.Contains(RogueCausewayWorld::ChunkFor(Site.Position)))++Count;
    return Count;
}
int32 URogueExpedition::GetCausewayAlcoveCount() const
{
    if(!Arena||!Arena->IsCausewayMap())return 0;
    int32 Count=0;for(const auto& Site:RogueCausewayWorld::Sites())
        if(Site.Kind==ERogueWorldSite::FuneraryAlcove&&UsedSites.Contains(RogueCausewayWorld::ChunkFor(Site.Position)))++Count;
    return Count;
}
bool URogueExpedition::IsCausewayGuardianComplete() const
{
    if(!Arena||!Arena->IsCausewayMap())return false;
    for(const auto& Entry:Encounters)if(Entry.Value.Kind==ERogueWorldSite::CausewayGuardian&&Entry.Value.State==ERogueEncounterState::Completed)return true;
    return false;
}
TArray<FRogueWorldChoice> URogueExpedition::GetCausewayChoices(ERogueWorldSite Kind) const
{
    TArray<FRogueWorldChoice> Out;FRogueWorldChoice Choice;Choice.ChoiceId=0;
    if(Kind==ERogueWorldSite::MemorialBrazier)
    {
        Choice.Title=TEXT("Light the memorial flame");
        Choice.Description=TEXT("Aeacus recovers for 0.3s longer after his attacks for each lit brazier. Find all three for 0.9s longer recovery.");
        Choice.CostText=TEXT("For this run. One use. No healing or additional rewards.");
    }
    else if(Kind==ERogueWorldSite::FuneraryAlcove)
    {
        Choice.Title=TEXT("Break the funerary seal");
        Choice.Description=TEXT("Recover 8 obols and scattered experience.");
        Choice.CostText=TEXT("One use. No equipment or Power Scroll.");
    }
    else if(Kind==ERogueWorldSite::CausewayGuardian)
    {
        Choice.Title=TEXT("Ring for the Silent Watch");
        Choice.Description=TEXT("Defeat a Gatebreaker Titan and three Oathbound Hoplites to recover 30 obols and experience.");
        Choice.bAvailable=!HasActiveEncounter();
        Choice.CostText=Choice.bAvailable?TEXT("Stay within the court. One attempt. No equipment or Power Scroll."):TEXT("Finish your current trial first.");
    }
    else return Out;
    Out.Add(MoveTemp(Choice));return Out;
}
void URogueExpedition::ApplyCausewayChoice(FIntPoint Id,ERogueWorldSite Kind,FVector Position)
{
    if(!Mode||!Arena||!Arena->IsCausewayMap())return;
    // Choose commits UsedSites before this method; no callback or reconstructed
    // actor can replay a gift. Counts read the ledger rather than actor state.
    if(Kind==ERogueWorldSite::MemorialBrazier)
        Mode->Announce(FString::Printf(TEXT("Memorial flames: %d / 3. Aeacus's recovery lasts %.1fs longer."),GetCausewayBrazierCount(),GetCausewayBrazierCount()*.3f),4.f);
    else if(Kind==ERogueWorldSite::FuneraryAlcove)
    {Mode->SpawnObols(Position+FVector(-35,0,0),8);SpawnExperience(Position+FVector(35,0,0),8);Mode->Announce(TEXT("The funerary seal opens. 8 obols and experience await."),3.f);}
    else if(Kind==ERogueWorldSite::CausewayGuardian)BeginEncounter(Id,Kind,Position);
}
