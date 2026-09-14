#pragma once
#include "RogueGameMode.h"
#include "RogueExpedition.h"
#include "RoguePickup.h"
#include "EngineUtils.h"

namespace RogueValidation
{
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
