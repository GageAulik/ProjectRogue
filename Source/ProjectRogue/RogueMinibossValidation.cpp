#include "RogueUnboundValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RoguePickup.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RogueSpriteComponent.h"
#include "RogueAudio.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void URogueUnboundValidationSubsystem::TickMiniboss(float Dt)
{
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();
    if(!Game||!Game->Hero)return;
    if(Stage>6)
    {
        Game->EndRun(false);Game->ReturnToPreparation();
        Check(!Game->HasActiveMiniboss()&&Game->Enemies.IsEmpty(),TEXT("Sanctuary return clears the complete miniboss encounter"));
        Finish();return;
    }
    if(!bPrepared)
    {
        if(Stage==1)
        {
            StartFixture(Game,TEXT("FallenHoplite"));
            Game->RunTime=Game->RunDuration/3.f;Game->Tick(0.f);
            Elite=Game->Miniboss;
            Check(IsValid(Elite)&&Elite->Kind==ARogueEnemy::MinibossKind,TEXT("Actual five-minute scheduler creates Asterion"));
            if(!IsValid(Elite)){Finish();return;}
            Elite->SetActorTickEnabled(false);Elite->Sprite->SetComponentTickEnabled(false);
            Check(Game->Hero->IsPointInCombatView(Elite->GetActorLocation(),65.f)&&
                FVector::Dist2D(Game->Hero->GetActorLocation(),Elite->GetActorLocation())>=Game->GetWardenArrivalMinimumDistance(),TEXT("Unmodified scheduler arrival is visible and separated before repositioning"));
            Check(FMath::IsNearlyEqual(Elite->MaxHealth,2600.f*(1.f+Game->RunTime/650.f),.05f)&&Elite->GetMinibossRecoveryRemaining()==2.4f,
                TEXT("Real authored health and vulnerable introduction are preserved"));
            Check(Elite->Sprite->GetAnimationProfile()!=nullptr&&Elite->Sprite->IsVisible(),TEXT("Miniboss uses a visible authored animation profile"));
        }
        bPrepared=true;PreparedFrame=GFrameCounter;StageStarted=Elapsed;return;
    }
    if(GFrameCounter<=PreparedFrame+3||Elapsed-StageStarted<.3f)return;
    if(!bObserved)
    {
        const auto Step=[&](float Time)
        {
            Game->RunTime+=Time;Elite->Tick(Time);
            Elite->Sprite->SetComponentTickEnabled(false);Elite->Sprite->AdvanceAnimation(Time);
            AdvanceEffects(Time);FRogueAudio::Tick(Game,Time);
        };
        if(Stage==1)AdvanceEffects(0.f);
        if(Stage==2)
        {
            Elite->SetActorLocation(FVector(-240,0,0));Game->Hero->SetActorLocation(FVector(60,0,0));
            for(int32 I=0;I<360&&Elite->TelegraphRemaining<=0.f;++I)Step(1.f/60.f);
            Check(Elite->GetMinibossAttackId()==0&&Elite->TelegraphRemaining>0.f,TEXT("Live Hornbreaker warning captures its direction"));
            Check(!Elite->CanRelocateForPursuit(),TEXT("Committed charge warning cannot re-enter elsewhere"));
        }
        else if(Stage==3)
        {
            const float Health=Game->Hero->Health;
            Game->Hero->SetActorLocation(Elite->GetMinibossOrigin()+FVector(150,230,0));
            for(int32 I=0;I<240&&Elite->GetMinibossRecoveryRemaining()<=0.f;++I)Step(1.f/60.f);
            Check(Elite->GetMinibossRecoveryRemaining()>0.f&&Game->Hero->Health==Health,TEXT("Moving out of the captured lane avoids the charge and opens recovery"));
        }
        else if(Stage==4)
        {
            Game->Hero->SetActorLocation(Elite->GetActorLocation()+FVector(100,0,0));
            for(int32 I=0;I<360&&Elite->TelegraphRemaining<=0.f;++I)Step(1.f/60.f);
            Check(Elite->GetMinibossAttackId()==1&&Elite->TelegraphRemaining>0.f,TEXT("Second pattern announces its inner safe circle and outer ring"));
        }
        else if(Stage==5)
        {
            const float Health=Game->Hero->Health;
            for(int32 I=0;I<180&&Elite->GetMinibossActiveRemaining()<=0.f;++I)Step(1.f/60.f);
            for(int32 I=0;I<27;++I)Step(1.f/60.f);
            Check(Elite->GetMinibossActiveRemaining()>0.f&&Elite->GetMinibossWaveRadius()>200.f&&Elite->GetMinibossWaveRadius()<330.f,
                TEXT("Actual expanding wave advances between its authored radii"));
            Check(Game->Hero->Health==Health,TEXT("Standing inside the inner circle survives the real wave"));
        }
        else if(Stage==6)
        {
            Game->Hero->SetActorLocation(Elite->GetActorLocation()+FVector(450,0,0));
            const int32 Kills=Game->Kills,Obols=Game->RunObols;const int64 GroundObols=Game->Obols->GetOutstandingAmount();
            Elite->TakeHit(Elite->Health+1000.f,false,0.f,false,TEXT("Effect.Validation"));
            Elite->Sprite->AdvanceAnimation(.12f);
            Check(Elite->bDead&&Game->Kills==Kills+1&&Game->RunObols==Obols&&Game->Obols->GetOutstandingAmount()==GroundObols+30&&Game->Phase==ERoguePhase::Playing&&!Game->bVictoryPending,
                TEXT("Ordinary death drops the named coin reward once and continues the expedition"));
            int32 Gear=0;for(TActorIterator<ARoguePickup> It(GetWorld());It;++It)if(It->bEquipment&&!It->IsActorBeingDestroyed())
            {++Gear;Check(It->Item.Rarity>=ERogueRarity::Rare,TEXT("Physical miniboss equipment reward meets the Rare floor"));}
            Check(Gear==1&&Game->Expedition->GetOutstandingExperience()>0,TEXT("One equipment offering and real XP remain in the ordinary pickup system"));
            Elite->TakeHit(100000.f,false);Check(Game->Kills==Kills+1&&Game->RunObols==Obols&&Game->Obols->GetOutstandingAmount()==GroundObols+30,TEXT("Repeated damage cannot duplicate the reward"));
            AdvanceEffects(.08f);
        }
        bObserved=true;PreparedFrame=GFrameCounter;StageStarted=Elapsed;return;
    }
    static const TCHAR* Names[]={TEXT(""),TEXT("01-Asterion-Arrival.png"),TEXT("02-Hornbreaker-Warning.png"),TEXT("03-Hornbreaker-Recovery.png"),
        TEXT("04-Labyrinth-Stomp-Warning.png"),TEXT("05-Labyrinth-Stomp-Wave.png"),TEXT("06-Asterion-Offering.png")};
    if(Shot(Names[Stage]))Advance();
}
