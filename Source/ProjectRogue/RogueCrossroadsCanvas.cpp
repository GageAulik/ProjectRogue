#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueWorldInteraction.h"
#include "RogueBackdropLayout.h"
#include "Engine/Canvas.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

void ARogueHUD::DrawMenuBackdrop(int32 Theme)
{
    MenuTheme=FMath::Clamp(Theme,0,7);
    if(MenuSceneMaterials.IsEmpty())
    {
        if(auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Crossroads/M_MenuAtlas.M_MenuAtlas")))
            for(int32 I=0;I<8;++I)
            {
                auto* M=UMaterialInstanceDynamic::Create(Parent,this);
                M->SetScalarParameterValue(TEXT("UScale"),.5f);M->SetScalarParameterValue(TEXT("VScale"),.25f);
                M->SetScalarParameterValue(TEXT("UOffset"),(I%2)*.5f);M->SetScalarParameterValue(TEXT("VOffset"),(I/2)*.25f);
                MenuSceneMaterials.Add(M);
            }
    }
    const FBox2D Cover=RogueBackdropLayout::Cover(FVector2D(Canvas->SizeX,Canvas->SizeY),FVector2D(320,200));
    if(MenuSceneMaterials.IsValidIndex(MenuTheme))
        DrawMaterial(MenuSceneMaterials[MenuTheme],Cover.Min.X,Cover.Min.Y,Cover.GetSize().X,Cover.GetSize().Y,0,0,1,1);
    else DrawBackdropArtCover(TEXT("MenuAtlas"),FVector2D(MenuTheme%2*.5f,MenuTheme/2*.25f),FVector2D(.5f,.25f));
}

void ARogueHUD::DrawFruitInteraction(ARogueGameMode* Game)
{
    DrawMenuBackdrop(6);
    const FLinearColor Ivory(.94f,.90f,.78f,1),Gold(.89f,.69f,.30f,1),Muted(.64f,.66f,.56f,1);
    Panel(305,170,830,570,true);
    Label(TEXT("FRUIT TREE"),720,208,30,Ivory,700,true,56,true);
    Label(TEXT("An ordinary-looking tree. An unexpected temptation."),720,276,15,Muted,730,true,66);
    const auto Choices=Game->GetRunInteractionChoices();
    TArray<int32> Current;for(const auto& C:Choices)Current.Add(C.ChoiceId);
    if(Current!=PresentedWorldChoices){PresentedWorldChoices=Current;WorldChoiceFocus=0;WorldChoiceKeyboardFocus=false;}
    if(!Pointer.Equals(WorldChoiceLastPointer,.5f))WorldChoiceKeyboardFocus=false;
    WorldChoiceLastPointer=Pointer;
    for(int32 I=0;I<Choices.Num();++I)
    {
        const auto& C=Choices[I];const float Y=363+I*143.f;
        const FBox2D Bounds(FVector2D(343,Y),FVector2D(1097,Y+127));
        if(!WorldChoiceKeyboardFocus&&Bounds.IsInside(Pointer))WorldChoiceFocus=I;
        Panel(343,Y,754,127,WorldChoiceFocus==I&&C.bAvailable);
        if(WorldChoiceFocus==I)Border(349,Y+6,742,115,Gold,2);
        Label(FString::Printf(TEXT("[%d]  %s"),I+1,*C.Title),365,Y+12,20,C.bAvailable?Ivory:Muted,705,false,36,true);
        Label(C.Description,365,Y+48,16,Ivory,705,false,40,false,true);
        Label(C.CostText,365,Y+93,13,Muted,705,false,28,false,true);
        if(C.bAvailable)AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,FName(*FString::Printf(TEXT("WorldChoice%d"),C.ChoiceId)),true);
    }
    Button(TEXT("CancelWorldChoice"),TEXT("LEAVE  [ESC]"),525,672,390,38);
    Label(TEXT("Choose once. Combat waits."),720,765,14,Ivory,730,true,35);
}
