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
    DrawRect(FLinearColor(.005f,.012f,.018f,.94f),0,0,Canvas->SizeX,Canvas->SizeY);
    if(Game->GetRunInteractionTitle()==TEXT("Fruit Tree")){DrawFruitInteraction(Game);return;}
    DrawMenuBackdrop(2);
    const TArray<FRogueWorldChoice> Choices=Game->GetRunInteractionChoices();
    const int32 Count=FMath::Min(3,Choices.Num());
    const bool bSpring=Game->GetRunInteractionTitle()==TEXT("Ambrosial Spring");
    const auto ChoiceX=[Count](int32 I){return (1440.f-(Count*388.f+FMath::Max(0,Count-1)*26.f))*.5f+I*414.f;};
    TArray<int32> Current;for(const auto& C:Choices)Current.Add(C.ChoiceId);
    if(Current!=PresentedWorldChoices){PresentedWorldChoices=Current;WorldChoiceFocus=0;WorldChoiceKeyboardFocus=false;}
    if(!Pointer.Equals(WorldChoiceLastPointer,.5f))WorldChoiceKeyboardFocus=false;
    WorldChoiceLastPointer=Pointer;
    if(!WorldChoiceKeyboardFocus)
        for(int32 I=0;I<Count;++I)
        {
            const float X=ChoiceX(I);
            if(FBox2D(FVector2D(X,221),FVector2D(X+388,767)).IsInside(Pointer))WorldChoiceFocus=I;
        }
    const bool Shrine=Choices.ContainsByPredicate([](const auto& C){return C.SchoolIndex>=0;});
    if(bSpring)SpringIcon(674,16,92,92);
    else Art(TEXT("MenuShrine"),667,16,106,92);
    Label(Game->GetRunInteractionTitle(),720,113,29,Ivory,1152,true,51,true);
    Label(bSpring?TEXT("Choose one gift for the rest of this run."):Shrine?TEXT("Three offerings. Choose one."):TEXT("Consider the offering."),720,171,15,Gold,1152,true,32);
    for(int32 I=0;I<Count;++I)
    {
        const auto& C=Choices[I];constexpr float W=388,H=546,Y=221;
        const float X=ChoiceX(I);
        const FBox2D Bounds(FVector2D(X,Y),FVector2D(X+W,Y+H));
        const bool Focus=WorldChoiceFocus==I;
        ArtFrame(TEXT("StonePanel"),96,15,X,Y,W,H,C.bAvailable?FLinearColor(1.04f,1.02f,.88f,1):FLinearColor(.65f,.70f,.67f,1));
        if(Focus&&C.bAvailable)Border(X+8,Y+8,W-16,H-16,FLinearColor(.70f,.47f,.15f,.85f),2.f);
        if(C.bAvailable)AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,FName(*FString::Printf(TEXT("WorldChoice%d"),C.ChoiceId)),true);
        BeginKeywordSource(FName(*FString::Printf(TEXT("ShrineOffering%d"),C.ChoiceId)),C.Title,Bounds,
            C.Description+TEXT("\n")+C.DurationText+TEXT("\n")+C.CostText);
        FRogueCanvasClip Clip(Canvas,UIOrigin,UIScale,FBox2D(FVector2D(X+24,Y+18),FVector2D(X+W-24,Y+H-18)));
        PixelIconFrame(X+140,Y+18,108,Focus&&C.bAvailable);
        if(C.SchoolIndex>=0)
        {
            const int32 SchoolIcons[]={52,53,54,55,56,57,58,59,88};
            PowerIcon(SchoolIcons[FMath::Clamp(C.SchoolIndex,0,8)],X+146,Y+23,96);
        }
        else if(bSpring)SpringIcon(X+146,Y+23,96,96);
        else Art(TEXT("MenuShrine"),X+146,Y+23,96,96);
        Label(FString::Printf(TEXT("OFFERING %d"),I+1),X+W*.5f,Y+131,11,Gold,W-52,true,25,true);
        Label(C.Title,X+W*.5f,Y+164,20,Ivory,W-52,true,79,true);
        Label(C.Description,X+28,Y+249,15,C.bAvailable?Ivory:Muted,W-56,false,137,false,true);
        if(!C.DurationText.IsEmpty())Label(C.DurationText,X+28,Y+390,12,Muted,W-56,false,45);
        if(!C.CostText.IsEmpty()||!Shrine)
            Label(C.CostText.IsEmpty()?TEXT("No cost"):C.CostText,X+28,Y+441,13,Muted,W-56,false,57,false,true);
        EndKeywordSource();
        Label(C.bAvailable?FString::Printf(TEXT("CHOOSE  [%d]"),I+1):TEXT("UNAVAILABLE"),X+W*.5f,Y+504,12,C.bAvailable?Gold:Muted,W-56,true,26,true);
    }
    if(!Count)Label(TEXT("This site has no remaining offerings."),720,438,22,Muted,1100,true,68);
    Label(TEXT("Combat waits. Hold ALT to inspect terms."),720,780,12,Muted,1100,true,26);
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
