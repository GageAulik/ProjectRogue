#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueWorldInteraction.h"
#include "RogueCanvasClip.h"
#include "RogueAudio.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARogueHUD::DrawWorldInteraction(ARogueGameMode* Game)
{
    if(!Game||!Canvas)return;
    const FLinearColor Ivory(.93f,.88f,.77f,1),Gold(.86f,.66f,.31f,1),Muted(.57f,.60f,.56f,1);
    DrawRect(FLinearColor(0,0,0,.94f),0,0,Canvas->SizeX,Canvas->SizeY);
    if(Game->GetRunInteractionTitle()==TEXT("Fruit Tree")){DrawFruitInteraction(Game);return;}
    DrawMenuBackdrop(2);
    const TArray<FRogueWorldChoice> Choices=Game->GetRunInteractionChoices();
    const int32 Count=FMath::Min(3,Choices.Num());
    const bool bSpring=Game->GetRunInteractionTitle()==TEXT("Ambrosial Spring");
    const auto ChoiceX=[Count](int32 I){return (1440.f-(Count*300.f+FMath::Max(0,Count-1)*40.f))*.5f+I*340.f;};
    TArray<int32> Current;for(const auto& C:Choices)Current.Add(C.ChoiceId);
    if(Current!=PresentedWorldChoices){PresentedWorldChoices=Current;WorldChoiceFocus=0;WorldChoiceKeyboardFocus=false;}
    if(!Pointer.Equals(WorldChoiceLastPointer,.5f))WorldChoiceKeyboardFocus=false;
    WorldChoiceLastPointer=Pointer;
    if(!WorldChoiceKeyboardFocus)
        for(int32 I=0;I<Count;++I)
        {
            const float X=ChoiceX(I);
            if(FBox2D(FVector2D(X,221),FVector2D(X+300,746)).IsInside(Pointer))WorldChoiceFocus=I;
        }
    const bool Shrine=Choices.ContainsByPredicate([](const auto& C){return C.SchoolIndex>=0;});
    MenuHeading(Game->GetRunInteractionTitle(),bSpring?TEXT("One gift for this descent"):Shrine?TEXT("Choose an offering"):TEXT("Consider the offering"),720,18,780);
    for(int32 I=0;I<Count;++I)
    {
        const auto& C=Choices[I];constexpr float W=300,H=525,Y=221;
        const float X=ChoiceX(I);
        const FBox2D Bounds(FVector2D(X,Y),FVector2D(X+W,Y+H));
        const bool Focus=WorldChoiceFocus==I;
        ThemeFrame(ERogueUIFrameRole::Panel,X,Y,W,H,Focus,false,C.bAvailable,Gold);
        if(C.bAvailable)AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,FName(*FString::Printf(TEXT("WorldChoice%d"),C.ChoiceId)),true);
        BeginKeywordSource(FName(*FString::Printf(TEXT("ShrineOffering%d"),C.ChoiceId)),C.Title,Bounds,
            C.Description+TEXT("\n")+C.DurationText+TEXT("\n")+C.CostText);
        FRogueCanvasClip Clip(Canvas,UIOrigin,UIScale,FBox2D(FVector2D(X+40,Y+18),FVector2D(X+W-40,Y+H-18)));
        if(C.SchoolIndex>=0)
        {
            const int32 SchoolIcons[]={52,53,54,55,56,57,58,59,88};
            DiamondPowerIcon(SchoolIcons[FMath::Clamp(C.SchoolIndex,0,8)],X+122,Y+23,56);
        }
        else if(bSpring)SpringIcon(X+122,Y+23,56,56);
        else Art(TEXT("MenuShrine"),X+122,Y+23,56,56);
        Label(C.Title,X+W*.5f,Y+127,19,Ivory,W-84,true,79,true);
        Line(X+42,Y+210,X+W-42,Y+210,Gold,.8f);
        Label(C.Description,X+42,Y+230,14,C.bAvailable?Ivory:Muted,W-84,false,137,false,true);
        if(!C.DurationText.IsEmpty())Label(C.DurationText,X+42,Y+367,12,Muted,W-84,false,45);
        if(!C.CostText.IsEmpty()||!Shrine)
            Label(C.CostText.IsEmpty()?TEXT("No cost"):C.CostText,X+42,Y+415,12,Muted,W-84,false,57,false,true);
        EndKeywordSource();
        // The entire offering is the action; retain one clear cue without a
        // redundant button frame inside that same hit region.
        Label(C.bAvailable?FString::Printf(TEXT("CHOOSE  [%d]"),I+1):TEXT("UNAVAILABLE"),X+W*.5f,Y+480,12,C.bAvailable?Gold:Muted,W-84,true,26,true);
    }
    if(!Count)Label(TEXT("This site has no remaining offerings."),720,438,22,Muted,1100,true,68);
    Label(TEXT("Hold ALT to inspect"),720,780,11,Muted,1100,true,26);
    Button(TEXT("CancelWorldChoice"),TEXT("LEAVE WITHOUT CHOOSING  [ESC]"),424,821,592,42);
}

void ARogueHUD::HandleWorldChoiceInput()
{
    auto* G=Mode();auto* PC=GetOwningPlayerController();
    if(!G||!PC||G->Phase!=ERoguePhase::Interacting||IsKeywordInputBlocked())return;
    const auto Choices=G->GetRunInteractionChoices();const int32 Count=FMath::Min(3,Choices.Num());if(!Count)return;
    if(PC->WasInputKeyJustPressed(EKeys::Left)){WorldChoiceFocus=(WorldChoiceFocus+Count-1)%Count;WorldChoiceKeyboardFocus=true;}
    if(PC->WasInputKeyJustPressed(EKeys::Right)){WorldChoiceFocus=(WorldChoiceFocus+1)%Count;WorldChoiceKeyboardFocus=true;}
    int32 Choice=INDEX_NONE;
    if(PC->WasInputKeyJustPressed(EKeys::One)||PC->WasInputKeyJustPressed(EKeys::NumPadOne))Choice=0;
    else if(PC->WasInputKeyJustPressed(EKeys::Two)||PC->WasInputKeyJustPressed(EKeys::NumPadTwo))Choice=1;
    else if(PC->WasInputKeyJustPressed(EKeys::Three)||PC->WasInputKeyJustPressed(EKeys::NumPadThree))Choice=2;
    else if(PC->WasInputKeyJustPressed(EKeys::Enter))Choice=WorldChoiceFocus;
    if(Choices.IsValidIndex(Choice)&&Choices[Choice].bAvailable)
        NotifyHitBoxClick(FName(*FString::Printf(TEXT("WorldChoice%d"),Choices[Choice].ChoiceId)));
}
