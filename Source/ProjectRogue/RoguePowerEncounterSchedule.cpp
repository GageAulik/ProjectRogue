#include "RogueGameMode.h"
#include "RoguePowerScrolls.h"
#include "RogueEncounterDirector.h"
#include "RogueCausewaySchedule.h"
#include "RogueExpedition.h"
#include "RogueProjectile.h"
#include "RogueHero.h"
#include "EngineUtils.h"

int32 ARogueGameMode::GetNextPowerEncounterIndex() const
{
    if(!bPowerEncounterScheduleActive||!PowerScrolls)return INDEX_NONE;
    for(int32 I=0;I<RogueEncounterDirector::PowerEncounterCount;++I)
        if(!PowerScrolls->IsEncounterDefeated(I))return I;
    return INDEX_NONE;
}

ARogueEnemy* ARogueGameMode::GetPowerEncounterEnemy(int32 Index) const
{
    return PowerEncounterEnemies.IsValidIndex(Index)?PowerEncounterEnemies[Index].Get():nullptr;
}

bool ARogueGameMode::HasCompletedPowerEncounters() const
{
    return !bPowerEncounterScheduleActive||(PowerScrolls&&PowerScrolls->GetDefeatedEncounterCount()==RogueEncounterDirector::PowerEncounterCount);
}

float ARogueGameMode::GetPowerEncounterDueTime(int32 Index) const
{return IsMourningCauseway()?RogueCausewaySchedule::ChampionTime(Index):RogueEncounterDirector::PowerEncounterTime(Index,RunDuration);}

void ARogueGameMode::TickPowerEncounterSchedule()
{
    if(!bPowerEncounterScheduleActive||!PowerScrolls||Phase!=ERoguePhase::Playing||bVictoryPending||!Hero)return;
    for(int32 Index=0;Index<RogueEncounterDirector::PowerEncounterCount;++Index)
    {
        if(PowerScrolls->IsEncounterDefeated(Index)||
            RunTime<GetPowerEncounterDueTime(Index)||
            RunTime<NextPowerEncounterAttempt[Index])continue;
        if(auto* Active=GetPowerEncounterEnemy(Index);IsValid(Active)&&!Active->bDead&&!Active->IsActorBeingDestroyed())continue;
        NextPowerEncounterAttempt[Index]=RunTime+1.f;
        // A missing actor retries only this reward identity. Neither another
        // champion nor a trial, ring or boss can postpone this event's clock.
        if(IsMourningCauseway())SpawnCausewayChampion(Index);
        else if(Index==1)
        {
            bMinibossEncounterStarted=false;Miniboss=nullptr;
            BeginMinibossEncounter(Index);
        }
        else SpawnEncounterFormation(RogueEncounterDirector::PowerEncounterFormation(Index),Index);
    }
}
