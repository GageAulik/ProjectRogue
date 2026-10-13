#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RogueBlessingLayout.h"
#include "RogueSelectionStyle.h"
#include "Engine/Canvas.h"
#include "Misc/App.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARogueHUD::DrawEvolutionNotice(ARogueGameMode* Game)
{
    if(!Game||!Game->Divinity||Game->bInSanctuary||Game->Phase==ERoguePhase::Victory||Game->Phase==ERoguePhase::Defeat)return;
    const FString Notice=Game->Divinity->GetEvolutionNotice();if(Notice.IsEmpty())return;
    // Draw after all modal screens. Its separate clock/queue cannot be replaced
    // by a combat announcement or hidden underneath consecutive level choices.
    const float Y=Game->Phase==ERoguePhase::ChoosingBoon?143.f:12.f;
    Panel(240,Y,960,44,true);
    Label(Notice,720,Y+8,12,FLinearColor(1.f,.86f,.42f),922,true,30);
    Game->Divinity->TickEvolutionNotice(FMath::Clamp(float(FApp::GetDeltaTime()),0.f,.1f));
}

bool ARogueHUD::HandleEvolutionInput()
{
    auto* Game=Mode();auto* Powers=Game?Game->Divinity.Get():nullptr;
    if(!Game||!Powers||!PlayerOwner||!Game->bRunOverviewOpen||(!bEvolutionSelectionOpen&&!Powers->IsEvolutionChoiceRequired()))return false;
    bEvolutionSelectionOpen=true;
    const auto Pressed=[&](const FKey& Key){return PlayerOwner->WasInputKeyJustPressed(Key);};
    if(Pressed(EKeys::Escape)||Pressed(EKeys::Gamepad_FaceButton_Right))
    {NavigateRunOverviewBack();EvolutionFocus=0;return true;}
    // Tab, pause and start are deliberately consumed while selection is required.
    if(Pressed(EKeys::Tab)||Pressed(EKeys::Gamepad_Special_Right))
    {if(!Powers->IsEvolutionChoiceRequired())Game->ToggleRunOverview();return true;}
    const auto Parents=Powers->GetEligibleEvolutionPowers();
    const auto Branches=RoguePowerAscension::ForParent(SelectedEvolutionParent);
    const bool PickingParent=SelectedEvolutionParent.IsNone();
    const int32 Count=PickingParent?Parents.Num():Branches.Num();if(Count<=0)return true;
    const int32 Horizontal=(Pressed(EKeys::Right)||Pressed(EKeys::D)||Pressed(EKeys::Gamepad_DPad_Right)?1:0)-
        (Pressed(EKeys::Left)||Pressed(EKeys::A)||Pressed(EKeys::Gamepad_DPad_Left)?1:0);
    const int32 Vertical=(Pressed(EKeys::Down)||Pressed(EKeys::S)||Pressed(EKeys::Gamepad_DPad_Down)?1:0)-
        (Pressed(EKeys::Up)||Pressed(EKeys::W)||Pressed(EKeys::Gamepad_DPad_Up)?1:0);
    if(Horizontal||Vertical){EvolutionFocus=(EvolutionFocus+Horizontal+Vertical*(PickingParent?2:1)+Count*2)%Count;bEvolutionKeyboardFocus=true;}
    EvolutionFocus=FMath::Clamp(EvolutionFocus,0,Count-1);
    if(Pressed(EKeys::Enter)||Pressed(EKeys::SpaceBar)||Pressed(EKeys::Gamepad_FaceButton_Bottom))
    {
        bEvolutionKeyboardFocus=true;
        const FName Choice=PickingParent?Parents[EvolutionFocus]:Branches[EvolutionFocus]->Id;
        NotifyHitBoxClick(FName(*((PickingParent?FString(TEXT("EvolutionParent.")):FString(TEXT("EvolutionSelect.")))+Choice.ToString())));
    }
    return true;
}

void ARogueHUD::DrawEvolutionChoices(ARogueGameMode* Game)
{
    auto* Powers=Game?Game->Divinity.Get():nullptr;if(!Powers)return;
    using namespace RogueSelectionStyle;
    // The original complete card paintings include a black backing.
    DrawRect(FLinearColor::Black,0,0,Canvas->SizeX,Canvas->SizeY);
    const auto& Definitions=URogueDivinity::GetDefinitions();
    if(!SelectedEvolutionParent.IsNone()&&!Powers->IsEvolutionEligible(SelectedEvolutionParent))SelectedEvolutionParent=NAME_None;
    FString Detail=FString::Printf(TEXT("Divine Sparks: %d"),Powers->GetDivineSparkCount());
    const int32 SelectedIndex=URogueDivinity::FindPower(SelectedEvolutionParent);
    if(Definitions.IsValidIndex(SelectedIndex))Detail=Definitions[SelectedIndex].Name+TEXT("  /  ")+Detail;
    SelectionChoiceHeader(TEXT("Divine Evolution"),Detail);
    if(!Powers->IsEvolutionChoiceRequired())Button(TEXT("EvolutionBack"),TEXT("BACK  [ESC]"),10,80,230,42);
    else if(!SelectedEvolutionParent.IsNone()&&Powers->GetEligibleEvolutionPowers().Num()>1)
        Button(TEXT("EvolutionBack"),TEXT("CHOOSE ANOTHER POWER"),10,80,230,42);
    const auto Eligible=Powers->GetEligibleEvolutionPowers();
    if(Powers->GetDivineSparkCount()<=0||Eligible.IsEmpty())
    {
        Label(TEXT("Upgrade a power three times, then spend a Divine Spark."),640,333,24,Ivory,940,true,94);
        Label(TEXT("Divine Sparks remain shielded until a power can evolve."),640,452,17,Muted,900,true,70);
        return;
    }
    if(SelectedEvolutionParent.IsNone())
    {
        Label(TEXT("Choose an eligible Power"),640,178,23,Ivory,950,true,48,true);
        // Six owned powers fit without random filtering or a hidden fourth offer.
        for(int32 I=0;I<Eligible.Num();++I)
        {
            const int32 Index=URogueDivinity::FindPower(Eligible[I]);if(!Definitions.IsValidIndex(Index))continue;
            const float X=105+(I%2)*548,Y=267+(I/2)*169;
            const bool Hover=FBox2D(FVector2D(X,Y),FVector2D(X+520,Y+148)).IsInsideOrOn(Pointer);
            const bool Selected=bEvolutionKeyboardFocus&&EvolutionFocus==I;
            ThemeFrame(ERogueUIFrameRole::Panel,X,Y,520,148,Hover,Selected,true,Bronze);
            SelectionPowerIcon(Definitions[Index].IconIndex,X+24,Y+30,78,Hover,Selected);
            Label(Definitions[Index].Name,X+119,Y+21,22,Ivory,369,false,47,true);
            Label(TEXT("Eligible for Evolution"),X+119,Y+71,14,Gold,369,false,30);
            // Choosing the parent uses the whole card, so the action label
            // does not need a second framed button.
            Label(TEXT("CHOOSE"),X+412.5f,Y+109,15,Ivory,153,true,23,true);
            AddHitBox(UIOrigin+FVector2D(X,Y)*UIScale,FVector2D(520,148)*UIScale,
                FName(*(TEXT("EvolutionParent.")+Eligible[I].ToString())),true,10);
        }
        Label(TEXT("Arrow keys or D-pad to select / Enter or A to choose"),640,800,12,Muted,1000,true,30);
        return;
    }
    const int32 ParentIndex=URogueDivinity::FindPower(SelectedEvolutionParent);
    const auto Branches=RoguePowerAscension::ForParent(SelectedEvolutionParent);
    for(int32 I=0;I<Branches.Num();++I)
    {
        const auto& Branch=*Branches[I];const FBox2D Card=RogueBlessingLayout::CardBounds(I,Branches.Num());
        const float X=Card.Min.X;
        const bool Hover=Card.IsInsideOrOn(Pointer),Selected=bEvolutionKeyboardFocus&&EvolutionFocus==I;
        ThemeFrame(ERogueUIFrameRole::ProtectedPowerCard,Card.Min.X,Card.Min.Y,Card.GetSize().X,Card.GetSize().Y,Hover,Selected,true,Bronze);
        SelectionPowerIcon(Definitions[ParentIndex].IconIndex,X+153,188,98,Hover,Selected,Gold);
        Label(Branch.Name,X+202,326,23,Gold,288,true,77,true);
        Label(TEXT("Evolution / Divine Spark × 1"),X+202,420,14,Ivory,288,true,31);
        Label(TEXT("Keeps upgrades / Same Power slot"),X+202,457,12,Muted,288,true,27);
        Rect(X+58,491,288,1,Bronze.CopyWithNewOpacity(.5f));
        Label(Branch.Description,X+58,510,16,Ivory,288,false,234);
        SelectionFrame(X+91,760,222,43,Hover,Selected,true,Bronze,2.5f);
        Label(TEXT("EVOLVE"),X+202,770,18,Ivory,190,true,26,true);
        AddHitBox(UIOrigin+Card.Min*UIScale,Card.GetSize()*UIScale,FName(*(TEXT("EvolutionSelect.")+Branch.Id.ToString())),true,10);
    }
    Label(TEXT("Arrow keys or D-pad to select / Enter or A to evolve"),640,877,11,Muted,1000,true,27);
}
