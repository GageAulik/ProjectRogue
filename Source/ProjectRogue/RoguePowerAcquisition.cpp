#include "RogueGameMode.h"
#include "RoguePowerScrolls.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueAudio.h"

bool ARogueGameMode::BeginPowerScrollChoice(int64 RewardId)
{
    if(Phase!=ERoguePhase::Playing||bRunOverviewOpen||bInSanctuary||!Hero||Hero->Health<=0.f||
        !PowerScrolls||!Divinity||ActivePowerScrollId!=0||!PowerScrolls->Reserve(RewardId))return false;
    ActivePowerScrollId=RewardId;
    const FName DraftId(*FString::Printf(TEXT("PowerScroll.%lld"),RewardId));
    Divinity->GenerateChoices(ERogueChoiceSource::PowerScroll,DraftId);
    if(BoonChoices.IsEmpty())
    {
        Divinity->SuspendChoices();PowerScrolls->Cancel(RewardId);ActivePowerScrollId=0;
        Announce(TEXT("No eligible powers are available. The scroll remains here."),3.f);
        return false;
    }
    Phase=ERoguePhase::ChoosingBoon;
    FRogueAudio::Play(this,TEXT("LevelUp"));
    return true;
}

void ARogueGameMode::CancelPowerScrollChoice()
{
    if(Phase!=ERoguePhase::ChoosingBoon||ActivePowerScrollId==0||!Divinity||
        Divinity->GetChoiceSource()!=ERogueChoiceSource::PowerScroll)return;
    Divinity->SuspendChoices();
    if(PowerScrolls)PowerScrolls->Cancel(ActivePowerScrollId);
    ActivePowerScrollId=0;Phase=ERoguePhase::Playing;
    OfferNextLevel();
}
