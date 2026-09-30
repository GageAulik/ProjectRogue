#pragma once
#include "RogueGameMode.h"
#include "RogueExpedition.h"
#include "RoguePickup.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "EngineUtils.h"

namespace RogueValidation
{
// Isolated visual/combat fixtures may request a particular build. They still
// obey source, ownership, prerequisite, rank and six-slot rules, but do not
// fabricate a collected world reward or invoke level-up healing. Never usable
// with a player's persistent profile or bound to a player input action.
inline bool GrantDiagnosticPowerRank(ARogueGameMode* Mode,FName Id,ERogueRarity Rarity=ERogueRarity::Common)
{
    if(!Mode||!Mode->Divinity||!Mode->Hero||!Mode->Progression||Mode->Progression->IsPersistentProfile())return false;
    auto* Powers=Mode->Divinity.Get();const int32 Index=Powers->FindPower(Id);
    if(!Powers->IsEligible(Index))return false;
    Powers->GenerateChoices(Powers->GetCategory(Id)==ERoguePowerCategory::Power&&Powers->GetRank(Id)==0?
        ERogueChoiceSource::PowerScroll:ERogueChoiceSource::LevelUp);
    Mode->Phase=ERoguePhase::ChoosingBoon;Mode->BoonChoices={Index};Mode->BoonChoiceRarities={Rarity};
    const bool bAcquired=Powers->AcquireChoice(0);
    if(bAcquired){Mode->Hero->RefreshStats();Mode->Phase=ERoguePhase::Playing;}
    return bAcquired;
}

// Synthetic drivers with disabled actor ticking must still use the ordinary
// crystal arrival, level-up choices and three playing-second victory window.
inline bool DrainVictoryCollection(ARogueGameMode* Mode)
{
    if(!Mode) return false;
    for(int32 Step=0;Step<1200 && Mode->bVictoryPending;++Step)
    {
        if(Mode->Phase==ERoguePhase::ChoosingBoon) {Mode->ChooseBoon(0);continue;}
        if(Mode->Phase!=ERoguePhase::Playing) break;
        Mode->Tick(1.f/60.f);
        for(TActorIterator<ARoguePickup> It(Mode->GetWorld());It;++It)
            if(!It->IsActorBeingDestroyed()) It->Tick(1.f/60.f);
    }
    return Mode->Phase==ERoguePhase::Victory;
}
}
