#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueSanctuaryUpgrades.h"
#include "RogueAudio.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace RogueBlessingUI
{
    FLinearColor Color(FName Id) { return Id==TEXT("BlessingReroll")?FLinearColor(.94f,.69f,.22f,1):
        Id==TEXT("BlessingBanish")?FLinearColor(.87f,.25f,.20f,1):FLinearColor(.39f,.78f,.48f,1); }
    FString Reason(URogueDivinity* Divinity,ARogueGameMode* Game,FName Action)
    {
        if(!Divinity||!Game) return TEXT("Unavailable");
        if(Action==TEXT("BlessingReroll")) return Divinity->GetRerollChoicesReason();
        if(Divinity->GetChoiceCharges(Action)<=0) return TEXT("No charges left");
        FString FirstReason;
        for(int32 I=0;I<Game->BoonChoices.Num();++I)
        {
            const FString Why=Action==TEXT("BlessingBanish")?Divinity->GetBanishChoiceReason(I):Divinity->GetLockChoiceReason(I);
            if(Why.IsEmpty()) return FString();
            if(FirstReason.IsEmpty()) FirstReason=Why;
        }
        return FirstReason.IsEmpty()?TEXT("No eligible blessings"):FirstReason;
    }
}

void ARogueHUD::BlessingActionIcon(FName Action,float X,float Y,float Size,FLinearColor Color)
{
    const auto Segment=[&](float A,float B,float C,float D,float Width=1.8f)
    { Line(X+A*Size,Y+B*Size,X+C*Size,Y+D*Size,Color,FMath::Max(.8f,Width*Size/36.f)); };
    const auto Arc=[&](float CX,float CY,float Radius,float Start,float End)
    {
        constexpr int32 Steps=22;
        for(int32 I=0;I<Steps;++I)
        {
            const float A=FMath::DegreesToRadians(FMath::Lerp(Start,End,float(I)/Steps));
            const float B=FMath::DegreesToRadians(FMath::Lerp(Start,End,float(I+1)/Steps));
            Segment(CX+FMath::Cos(A)*Radius,CY+FMath::Sin(A)*Radius,CX+FMath::Cos(B)*Radius,CY+FMath::Sin(B)*Radius);
        }
    };
    if(Action==TEXT("BlessingReroll"))
    {
        Arc(.5f,.5f,.35f,-152.f,-8.f);Arc(.5f,.5f,.35f,28.f,172.f);
        Segment(.84f,.45f,.67f,.37f);Segment(.84f,.45f,.88f,.26f);
        Segment(.16f,.55f,.33f,.63f);Segment(.16f,.55f,.12f,.74f);
    }
    else if(Action==TEXT("BlessingBanish"))
    {
        Arc(.5f,.5f,.36f,0,360);Segment(.24f,.77f,.77f,.23f,2.5f);
    }
    else
    {
        Arc(.5f,.39f,.21f,180,360);Segment(.29f,.39f,.29f,.50f);Segment(.71f,.39f,.71f,.50f);
        Segment(.20f,.50f,.80f,.50f);Segment(.80f,.50f,.80f,.89f);
        Segment(.80f,.89f,.20f,.89f);Segment(.20f,.89f,.20f,.50f);
        Arc(.5f,.66f,.035f,0,360);Segment(.5f,.69f,.5f,.78f,2.2f);
    }
}

void ARogueHUD::DrawBlessingActions(ARogueGameMode* Game)
{
    if(!Game||!Game->Divinity) return;
    const auto& Catalog=RogueSanctuaryUpgrades::BlessingCatalog();
    for(int32 I=0;I<Catalog.Num();++I)
    {
        const auto& D=Catalog[I];const float X=1283.f,Y=300.f+I*166.f,W=140.f;
        const FString Reason=RogueBlessingUI::Reason(Game->Divinity,Game,D.Id);
        const bool Enabled=Reason.IsEmpty(),Armed=ArmedGiftAction==D.Id;
        const bool Hover=Pointer.X>=X&&Pointer.X<=X+W&&Pointer.Y>=Y&&Pointer.Y<=Y+95;
        FLinearColor Accent=RogueBlessingUI::Color(D.Id);if(!Enabled) Accent*=.42f;Accent.A=1.f;
        FLinearColor FrameTint=!Enabled?FLinearColor(.38f,.39f,.39f,.9f):Hover?FLinearColor(1.25f,1.13f,.84f,1):
            Armed?FLinearColor(1.1f,1.f,.74f,1):FLinearColor::White;
        if(Enabled&&Hover&&PlayerOwner&&PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton))
            FrameTint=FrameTint*FLinearColor(.86f,.86f,.86f,1.f);
        // Compact action tiles need a quiet rim, not long-button endcaps.
        ThemeFrame(ERogueUIFrameRole::Panel,X,Y,W,95,false,false,true,Accent,true,FrameTint);
        BeginKeywordSource(FName(*(TEXT("BlessingAction_")+D.Id.ToString())),D.Name,
            FBox2D(FVector2D(X,Y),FVector2D(X+W,Y+155)),D.Description);
        BlessingActionIcon(D.Id,X+16,Y+18,37,Accent);
        Label(FString::FromInt(Game->Divinity->GetChoiceCharges(D.Id)),X+104,Y+15,28,Accent,55,true,43,true);
        Label(D.Name,X+W*.5f,Y+59,16,Accent,W-12,true,29,true);
        Label(D.Id==TEXT("BlessingReroll")?TEXT("[R]"):D.Id==TEXT("BlessingBanish")?TEXT("[X] + click"):TEXT("[L] + click"),
            X+W*.5f,Y+103,11,FLinearColor(.61f,.64f,.59f,1),W-8,true,22);
        if(!Enabled) Label(Reason,X+W*.5f,Y+127,11,FLinearColor(.52f,.54f,.50f,1),W-8,true,34);
        EndKeywordSource();
        if(Enabled) AddHitBox(UIOrigin+FVector2D(X,Y)*UIScale,FVector2D(W,95)*UIScale,
            FName(*(TEXT("GiftAction_")+D.Id.ToString())),true,20);
    }
    FString Message;
    if(!GiftActionStatus.IsEmpty()&&GetWorld()&&GetWorld()->GetRealTimeSeconds()<GiftActionStatusUntil) Message=GiftActionStatus;
    else if(ArmedGiftAction==TEXT("BlessingLock")) Message=Game->Divinity->GetChoiceSource()==ERogueChoiceSource::PowerScroll?
        TEXT("Choose a Power to keep for the next Power Scroll. [Esc] cancel"):
        TEXT("Choose a blessing to keep for the next level-up. [Esc] cancel");
    else if(ArmedGiftAction==TEXT("BlessingBanish")) Message=TEXT("Choose a blessing to banish for this run. [Esc] cancel");
    if(!Message.IsEmpty()) Label(Message,640,139,12,FLinearColor(.82f,.76f,.59f,1),1160,true,22);
}

void ARogueHUD::HandleBlessingAction(FName Action)
{
    if(IsKeywordInputBlocked()) return;
    ARogueGameMode* Game=Mode();
    if(!Game||Game->Phase!=ERoguePhase::ChoosingBoon||Game->bRunOverviewOpen||!Game->Divinity||
        LastGiftAcceptedFrame==GFrameCounter||!RogueSanctuaryUpgrades::FindBlessing(Action)) return;
    const FString Reason=RogueBlessingUI::Reason(Game->Divinity,Game,Action);
    if(!Reason.IsEmpty())
    {
        GiftActionStatus=Reason;GiftActionStatusUntil=GetWorld()->GetRealTimeSeconds()+4.;return;
    }
    if(Action!=TEXT("BlessingReroll"))
    {
        ArmedGiftAction=ArmedGiftAction==Action?NAME_None:Action;
        GiftActionStatus.Reset();FRogueAudio::Play(this,TEXT("Menu"));return;
    }
    if(Game->Divinity->RerollChoices())
    {
        PresentedGiftChoices.Reset();PresentedGiftRarities.Reset();LastGiftAcceptedFrame=GFrameCounter;
        ArmedGiftAction=NAME_None;GiftActionStatus=TEXT("Blessings rerolled. Locked offers kept.");
        GiftActionStatusUntil=GetWorld()->GetRealTimeSeconds()+4.;FRogueAudio::Play(this,TEXT("Menu"));
    }
}

bool ARogueHUD::HandleBlessingCard(int32 Choice)
{
    if(IsKeywordInputBlocked()) return false;
    ARogueGameMode* Game=Mode();
    if(!Game||Game->Phase!=ERoguePhase::ChoosingBoon||Game->bRunOverviewOpen||!Game->Divinity||
        !Game->BoonChoices.IsValidIndex(Choice)||LastGiftAcceptedFrame==GFrameCounter||
        PresentedGiftChoices!=Game->BoonChoices||PresentedGiftRarities!=Game->BoonChoiceRarities) return false;
    FName Action=ArmedGiftAction;
    if(PlayerOwner&&PlayerOwner->IsInputKeyDown(EKeys::L)) Action=TEXT("BlessingLock");
    else if(PlayerOwner&&PlayerOwner->IsInputKeyDown(EKeys::X)) Action=TEXT("BlessingBanish");
    if(Action.IsNone()) return ChooseGift(Choice);
    const bool Locking=Action==TEXT("BlessingLock");
    const FString Reason=Locking?Game->Divinity->GetLockChoiceReason(Choice):Game->Divinity->GetBanishChoiceReason(Choice);
    if(!Reason.IsEmpty())
    {
        GiftActionStatus=Reason;GiftActionStatusUntil=GetWorld()->GetRealTimeSeconds()+4.;return false;
    }
    const bool Changed=Locking?Game->Divinity->LockChoice(Choice):Game->Divinity->BanishChoice(Choice);
    if(Changed)
    {
        LastGiftAcceptedFrame=GFrameCounter;ArmedGiftAction=NAME_None;
        if(!Locking) { PresentedGiftChoices.Reset();PresentedGiftRarities.Reset(); }
        GiftActionStatus=Locking?(Game->Divinity->GetChoiceSource()==ERogueChoiceSource::PowerScroll?
            TEXT("Power locked for the next Power Scroll. Choose your Power."):
            TEXT("Blessing locked for the next level-up. Choose your blessing.")):TEXT("Power banished for this run.");
        GiftActionStatusUntil=GetWorld()->GetRealTimeSeconds()+4.;FRogueAudio::Play(this,TEXT("Menu"));
    }
    return Changed;
}
