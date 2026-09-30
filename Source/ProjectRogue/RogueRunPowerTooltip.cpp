#include "RogueHUD.h"
#include "RoguePowerTooltip.h"
#include "RogueGameMode.h"
#include "RogueCanvasClip.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARogueHUD::DrawRunPowerTooltip(ARogueGameMode* Game)
{
    const bool bInsidePrevious=BuildTooltipBounds.bIsValid&&BuildTooltipBounds.IsInsideOrOn(Pointer);
    FName Hovered;
    // The foreground tooltip owns its area, so underlying cards cannot replace
    // the text while the player moves into it to scroll or inspect a term.
    if(bInsidePrevious)Hovered=BuildHoverId;
    else for(const auto& Pair:BuildHoverRegions)if(Pair.Value.IsInsideOrOn(Pointer)){Hovered=Pair.Key;BuildHoverSource=Pair.Value;break;}
    if(Hovered.IsNone()&&!BuildHoverId.IsNone()&&BuildTooltipBounds.bIsValid)
    {
        const FBox2D Bridge(FVector2D(FMath::Min(BuildHoverSource.Min.X,BuildTooltipBounds.Min.X),BuildHoverSource.Min.Y),
            FVector2D(FMath::Max(BuildHoverSource.Max.X,BuildTooltipBounds.Max.X),BuildHoverSource.Max.Y));
        if(Bridge.IsInsideOrOn(Pointer))Hovered=BuildHoverId;
    }
    if(Hovered.IsNone())
    {BuildHoverId=NAME_None;BuildTooltipBounds=FBox2D(ForceInit);BuildTooltipText.Reset();BuildTooltipScroll=0;BuildTooltipMaxScroll=0;return;}
    if(Hovered!=BuildHoverId){BuildHoverId=Hovered;BuildTooltipScroll=0;}
    FString Id=Hovered.ToString();Id.RemoveFromStart(TEXT("Card:"));
    const auto Content=RoguePowerTooltip::Describe(Game,FName(*Id));
    BuildTooltipText=Content.SearchableText();if(Content.Title.IsEmpty())return;
    const FLinearColor Ivory(.94f,.89f,.77f,1),Gold(.93f,.71f,.35f,1),Muted(.70f,.73f,.70f,1);
    const float Width=ReadingScale>1.15f?560.f:460.f,Padding=22.f,TextWidth=Width-Padding*2-12.f;
    struct FRow {FString Text;float Size,Height;FLinearColor Color;bool bDisplay;};
    TArray<FRow> Header,Rows;
    const auto Add=[&](TArray<FRow>& Into,const FString& Text,float Size,FLinearColor Color,bool bDisplay=false,float Gap=9.f)
    {
        TArray<FString> Paragraphs;Text.ParseIntoArray(Paragraphs,TEXT("\n"),false);
        for(const auto& Paragraph:Paragraphs)
        {
            TArray<FString> Words;Paragraph.ParseIntoArray(Words,TEXT(" "),true);FString LineText;
            const auto Emit=[&](){Into.Add({LineText,Size,MeasureLineHeight(Size,bDisplay)+2.f,Color,bDisplay});LineText.Reset();};
            for(const FString& Word:Words)
            {
                const FString Candidate=LineText.IsEmpty()?Word:LineText+TEXT(" ")+Word;
                if(MeasureLabel(Candidate,Size,bDisplay)<=TextWidth-4){LineText=Candidate;continue;}
                if(!LineText.IsEmpty())Emit();
                for(TCHAR Character:Word)
                {if(!LineText.IsEmpty()&&MeasureLabel(LineText+FString::Chr(Character),Size,bDisplay)>TextWidth-4)Emit();LineText.AppendChar(Character);}
            }
            if(!LineText.IsEmpty()||Words.IsEmpty())Emit();
        }
        if(!Into.IsEmpty())Into.Last().Height+=Gap;
    };
    Add(Header,Content.Title,21,Gold,true,9);Add(Header,Content.Metadata,13,Muted,false,12);
    for(const auto& Section:Content.Sections)
    {Add(Rows,Section.Heading,15,Gold,false,5);Add(Rows,Section.Detail,15,Ivory,false,14);}
    float HeaderHeight=0,BodyHeight=0;for(const auto& Row:Header)HeaderHeight+=Row.Height;for(const auto& Row:Rows)BodyHeight+=Row.Height;
    const float FooterHeight=MeasureLineHeight(12)+15.f;
    const float Height=FMath::Min(820.f,Padding*2+HeaderHeight+BodyHeight+FooterHeight);
    FBox2D PlacementSource=BuildHoverSource;
    // Leave the entire six-slot strip exposed so moving between adjacent icons
    // replaces the tooltip immediately, without passing through an overlay.
    if(PlacementSource.Max.X<=306)PlacementSource.Max.X=306;
    BuildTooltipBounds=RoguePowerTooltip::Place(PlacementSource,FVector2D(Width,Height));
    const float X=BuildTooltipBounds.Min.X,Y=BuildTooltipBounds.Min.Y;
    AddHitBox(UIOrigin+BuildTooltipBounds.Min*UIScale,BuildTooltipBounds.GetSize()*UIScale,TEXT("BuildHoverSurface"),true,100);
    const float BodyTop=Y+Padding+HeaderHeight,BodyBottom=Y+Height-Padding-FooterHeight;
    BuildTooltipMaxScroll=FMath::Max(0.f,BodyHeight-(BodyBottom-BodyTop));
    if(PlayerOwner&&!IsKeywordInputBlocked())
    {
        if(PlayerOwner->WasInputKeyJustPressed(EKeys::MouseScrollDown))BuildTooltipScroll+=90.f;
        if(PlayerOwner->WasInputKeyJustPressed(EKeys::MouseScrollUp))BuildTooltipScroll-=90.f;
    }
    BuildTooltipScroll=FMath::Clamp(BuildTooltipScroll,0.f,BuildTooltipMaxScroll);
    Rect(X+6,Y+6,Width,Height,FLinearColor(0,0,0,.7f));Rect(X,Y,Width,Height,FLinearColor(.008f,.014f,.021f,1));
    ArtFrame(TEXT("StonePanel"),96,9,X,Y,Width,Height);Border(X+5,Y+5,Width-10,Height-10,FLinearColor(.40f,.30f,.17f,1),1);
    float TextY=Y+Padding;
    for(const auto& Row:Header){Label(Row.Text,X+Padding,TextY,Row.Size,Row.Color,TextWidth,false,Row.Height,Row.bDisplay);TextY+=Row.Height;}
    Line(X+Padding,BodyTop-8,X+Width-Padding,BodyTop-8,FLinearColor(.38f,.28f,.15f,1),1);
    BeginKeywordSource(FName(*(TEXT("BuildHover.")+Id)),Content.Title,BuildTooltipBounds);
    {
        FRogueCanvasClip Clip(Canvas,UIOrigin,UIScale,FBox2D(FVector2D(X+Padding,BodyTop),FVector2D(X+Width-Padding,BodyBottom)));
        TextY=BodyTop-BuildTooltipScroll;
        for(const auto& Row:Rows)
        {if(TextY+Row.Height>BodyTop&&TextY<BodyBottom)Label(Row.Text,X+Padding,TextY,Row.Size,Row.Color,TextWidth,false,Row.Height,Row.bDisplay);TextY+=Row.Height;}
    }
    EndKeywordSource();
    if(BuildTooltipMaxScroll>0)
    {
        const float Track=BodyBottom-BodyTop,Thumb=FMath::Max(30.f,Track*Track/BodyHeight);
        Rect(X+Width-15,BodyTop,3,Track,FLinearColor(.13f,.15f,.16f,1));
        Rect(X+Width-15,BodyTop+(Track-Thumb)*BuildTooltipScroll/BuildTooltipMaxScroll,3,Thumb,Gold);
    }
    Label(BuildTooltipMaxScroll>0?TEXT("Mouse wheel: scroll / ALT: inspect terms"):TEXT("ALT: inspect underlined terms"),X+Padding,Y+Height-Padding-FooterHeight+12,12,Muted,TextWidth,false,FooterHeight);
}
