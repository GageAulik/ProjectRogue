#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RoguePlayerController.h"
#include "RogueWorldInteraction.h"
#include "RogueEnemy.h"
#include "RogueDivinity.h"
#include "RogueSelectionStyle.h"
#include "Engine/Canvas.h"

void ARogueHUD::DrawNearbyInteractionPrompt(ARogueGameMode* Game)
{
    if(!Game || !Canvas || !PlayerOwner || UIScale<=0.f || Game->bSanctuaryMenuOpen || Game->bRunOverviewOpen) return;
    if(Game->Phase!=ERoguePhase::Playing && !(Game->Phase==ERoguePhase::Preparation && Game->bInSanctuary)) return;
    Game->RefreshInteractionFocus();
    FRogueInteractionPrompt Prompt;
    if(!Game->GetFocusedInteraction(Prompt)) return;
    const auto* Controller=Cast<ARoguePlayerController>(PlayerOwner);
    const FString Key=Controller?Controller->GetInteractionGlyph():ARoguePlayerController::GetInteractKey().GetDisplayName().ToString();
    // Typography helpers already include ReadingScale and UIScale. Keep font
    // sizes unscaled; only the surrounding cap padding needs the reading scale.
    const float KeyPadding=8.f*ReadingScale,KeyGap=14.f*ReadingScale;
    const auto KeyHeight=[&](float Size)
    {return FMath::Max(42.f*ReadingScale,MeasureLineHeight(Size,true)+12.f*ReadingScale);};
    const auto KeyWidth=[&](float Size)
    {return FMath::Max(KeyHeight(Size),MeasureLabel(Key,Size,true)+KeyPadding*2.f+2.f);};
    const auto DrawKeycap=[&](float X,float Y,float W,float H,float Size)
    {
        const FLinearColor Bronze(.42f,.35f,.23f,1.f),EdgeLight(.57f,.48f,.33f,1.f);
        const FLinearColor EdgeShade(.18f,.15f,.10f,1.f),KeyRed(.92f,.18f,.13f,1.f);
        Rect(X+2.f,Y+3.f,W,H,FLinearColor(0,0,0,.65f));
        Rect(X,Y,W,H,FLinearColor(.045f,.043f,.036f,.98f));
        Border(X,Y,W,H,Bronze,1.f);
        Line(X+2.f,Y+1.f,X+W-3.f,Y+1.f,EdgeLight,1.f);
        Line(X+1.f,Y+2.f,X+1.f,Y+H-3.f,Bronze,1.f);
        Line(X+2.f,Y+H-1.f,X+W-2.f,Y+H-1.f,EdgeShade,2.f);
        Rect(X+4.f,Y+4.f,W-8.f,H-8.f,FLinearColor(.015f,.017f,.016f,.98f));
        Border(X+4.f,Y+4.f,W-8.f,H-8.f,EdgeShade,1.f);
        // Short irregular highlights weather the thin bronze rim without an
        // ornate icon frame competing with the single interaction letter.
        Line(X+5.f,Y,X+W*.28f,Y,EdgeLight,1.5f);
        Line(X+W*.68f,Y+H,X+W-5.f,Y+H,Bronze,1.5f);
        Rect(X,Y,2.f,2.f,EdgeShade);Rect(X+W-2.f,Y+H-2.f,2.f,2.f,EdgeShade);
        const float TextHeight=MeasureLineHeight(Size,true);
        const float TextY=Y+(H-TextHeight)*.5f;
        Label(Key,X+W*.5f+1.f,TextY+1.f,Size,FLinearColor(0,0,0,.9f),W-KeyPadding*2.f,true,TextHeight+2.f,true);
        Label(Key,X+W*.5f,TextY,Size,KeyRed,W-KeyPadding*2.f,true,TextHeight+2.f,true);
    };
    if(Game->bInSanctuary)
    {
        // Lobby navigation stays in the world; only the current action occupies
        // the bottom safe area. Anchor this row to the actual viewport so an
        // ultrawide display does not change its center or bottom clearance.
        float Size=26.f,KeySize=28.f;
        const float MaximumWidth=FMath::Min(900.f,(Canvas->SizeX-64.f)/UIScale);
        while(Size>16.f&&KeyWidth(KeySize)+KeyGap+MeasureLabel(Prompt.Action,Size)+2.f>MaximumWidth)
        {Size-=.5f;KeySize-=.5f;}
        const float CapWidth=KeyWidth(KeySize),CapHeight=KeyHeight(KeySize);
        const float ActionWidth=FMath::Min(MeasureLabel(Prompt.Action,Size)+2.f,MaximumWidth-CapWidth-KeyGap);
        const float ActionHeight=MeasureLineHeight(Size)*(MeasureLabel(Prompt.Action,Size)+2.f>ActionWidth?2.f:1.f);
        const float RowWidth=CapWidth+KeyGap+ActionWidth,Height=FMath::Max(CapHeight,ActionHeight);
        const float Center=(Canvas->SizeX*.5f-UIOrigin.X)/UIScale;
        const float BottomClearance=FMath::Clamp(Canvas->SizeY*(64.f/1080.f),42.f,96.f);
        const float Y=(Canvas->SizeY-BottomClearance-UIOrigin.Y)/UIScale-Height;
        const float X=Center-RowWidth*.5f;
        DrawKeycap(X,Y+(Height-CapHeight)*.5f,CapWidth,CapHeight,KeySize);
        const float ActionX=X+CapWidth+KeyGap,ActionY=Y+(Height-ActionHeight)*.5f;
        Label(Prompt.Action,ActionX+1.f,ActionY+1.f,Size,FLinearColor(0,0,0,.9f),ActionWidth,false,ActionHeight+2.f);
        Label(Prompt.Action,ActionX,ActionY,Size,RogueSelectionStyle::Ivory,ActionWidth,false,ActionHeight+2.f);
        return;
    }
    FVector2D FootPixel,AnchorPixel;
    if(!PlayerOwner->ProjectWorldLocationToScreen(Prompt.WorldPosition,FootPixel,false) ||
        !PlayerOwner->ProjectWorldLocationToScreen(Prompt.WorldAnchor,AnchorPixel,false)) return;
    // A partially visible tall prop can keep its label inside the safe viewport,
    // but an offscreen object must not leave a detached interaction instruction.
    if(FootPixel.X<0 || FootPixel.Y<0 || FootPixel.X>Canvas->SizeX || FootPixel.Y>Canvas->SizeY) return;
    const FVector2D Anchor=(AnchorPixel-UIOrigin)/UIScale;
    const FString Action=Prompt.Action;
    float NameSize=21.f,ActionSize=22.f,KeySize=24.f;
    constexpr float Padding=18.f,VerticalPadding=14.f,RowGap=9.f,MinimumWidth=280.f;
    const float MaximumWidth=FMath::Min(520.f,(Canvas->SizeX-48.f)/UIScale);
    const float InnerWidth=MaximumWidth-Padding*2.f-4.f;
    while(NameSize>15.f && MeasureLabel(Prompt.ObjectName,NameSize,true)+2.f>InnerWidth) NameSize-=.5f;
    while(ActionSize>16.f && MeasureLabel(Action,ActionSize)+2.f+KeyWidth(KeySize)+KeyGap>InnerWidth)
    {ActionSize-=.5f;KeySize-=.5f;}
    const float NameWidth=MeasureLabel(Prompt.ObjectName,NameSize,true)+2.f;
    const float NameHeight=MeasureLineHeight(NameSize,true)*(NameWidth>InnerWidth?2.f:1.f);
    const float CapWidth=KeyWidth(KeySize),CapHeight=KeyHeight(KeySize);
    const float ActionWidth=FMath::Min(MeasureLabel(Action,ActionSize)+2.f,InnerWidth-CapWidth-KeyGap);
    const float ActionHeight=MeasureLineHeight(ActionSize)*(MeasureLabel(Action,ActionSize)+2.f>ActionWidth?2.f:1.f);
    const float RowWidth=CapWidth+KeyGap+ActionWidth,RowHeight=FMath::Max(CapHeight,ActionHeight);
    const float Width=FMath::Clamp(FMath::Max(NameWidth,RowWidth)+Padding*2.f+4.f,MinimumWidth,MaximumWidth);
    const float Height=NameHeight+RowHeight+VerticalPadding*2.f+RowGap;
    const bool bPlaying=Game->Phase==ERoguePhase::Playing;
    const float SafeTop=bPlaying?18.f:90.f,SafeBottom=bPlaying?882.f:832.f;
    const FVector2D Preferred(FMath::Clamp(float(Anchor.X)-Width*.5f,18.f,1422.f-Width),
        FMath::Clamp(float(Anchor.Y)-Height-10.f,SafeTop,SafeBottom-Height));
    FVector2D Position=Preferred;
    if(bPlaying)
    {
        // Nearby tall objects can project their labels into the timer or an
        // active announcement. Choose the nearest clear placement around those
        // actual HUD regions instead of drawing over existing text.
        const bool bBoss=IsValid(Game->Boss)&&Game->Boss->Health>0;
        const float HeaderOffset=ObjectiveHeaderOffset(Game);
        TArray<FBox2D> Reserved;
        // Bounds use the 1440x900 reference canvas and include a small visual gutter.
        Reserved.Add(GetTimerHUDRect().ExpandBy(8.f));
        if(bBoss||Game->HasActiveMiniboss()) Reserved.Emplace(FVector2D(367,50+HeaderOffset),FVector2D(1073,140+HeaderOffset+32*FMath::Max(0.f,ReadingScale-1.f)));
        Reserved.Emplace(FVector2D(1199,10),FVector2D(1405,216)); // Minimap circle + frame.
        Reserved.Add(GetRunObolsHUDRect().ExpandBy(6.f));
        Reserved.Emplace(FVector2D(374,748),FVector2D(1066,899)); // Centered health, charges and portrait.
        Reserved.Emplace(FVector2D(92,879),FVector2D(1348,900)); // Framed XP track.
        Reserved.Emplace(FVector2D(26,856),FVector2D(194,896)); // Tab hint.
        Reserved.Emplace(FVector2D(1188,856),FVector2D(1422,896)); // Manual-aim hint.
        if(Game->Divinity && Game->Divinity->GetRank(TEXT("RimeWard")))
            Reserved.Emplace(FVector2D(1070,786),FVector2D(1144,864));
        if(Game->AnnouncementRemaining>0&&!Game->Announcement.IsEmpty())
            Reserved.Emplace(FVector2D(358,132+HeaderOffset),FVector2D(1082,230+HeaderOffset+32*FMath::Max(0.f,ReadingScale-1.f)));
        if(ObjectiveHUDRect.bIsValid) Reserved.Add(ObjectiveHUDRect);
        if(!Game->GetWorldBlessingText().IsEmpty())
            Reserved.Emplace(FVector2D(477,719),FVector2D(963,760));
        TArray<FVector2D> Candidates={Preferred,FVector2D(Preferred.X,(FootPixel.Y-UIOrigin.Y)/UIScale+18)};
        for(const FBox2D& Region:Reserved)
        {
            Candidates.Add(FVector2D(Region.Min.X-Width-12,Preferred.Y));
            Candidates.Add(FVector2D(Region.Max.X+12,Preferred.Y));
            Candidates.Add(FVector2D(Preferred.X,Region.Min.Y-Height-12));
            Candidates.Add(FVector2D(Preferred.X,Region.Max.Y+12));
        }
        Candidates.Add(FVector2D(720-Width*.5f,480));
        double BestDistance=TNumericLimits<double>::Max();
        for(FVector2D Candidate:Candidates)
        {
            Candidate.X=FMath::Clamp(Candidate.X,18.,1422.-Width);
            Candidate.Y=FMath::Clamp(Candidate.Y,double(SafeTop),double(SafeBottom-Height));
            const FBox2D Bounds(Candidate,Candidate+FVector2D(Width,Height));
            if(Reserved.ContainsByPredicate([&](const FBox2D& Region){return Region.Intersect(Bounds);})) continue;
            const double Distance=(Candidate-Preferred).SizeSquared();
            if(Distance<BestDistance) {BestDistance=Distance;Position=Candidate;}
        }
        if(BestDistance==TNumericLimits<double>::Max()) return;
    }
    const float X=Position.X,Y=Position.Y;
    // Keep expedition prompts beside their world object, with the same readable
    // red keycap and ivory action as the lobby inside the existing outer frame.
    SelectionFrame(X,Y,Width,Height,false,false,true,RogueSelectionStyle::Bronze,3.f);
    Label(Prompt.ObjectName,X+Width*.5f,Y+VerticalPadding,NameSize,RogueSelectionStyle::Ivory,Width-Padding*2.f,true,NameHeight+1.f,true);
    const float RowY=Y+VerticalPadding+NameHeight+RowGap,RowX=X+(Width-RowWidth)*.5f;
    DrawKeycap(RowX,RowY+(RowHeight-CapHeight)*.5f,CapWidth,CapHeight,KeySize);
    Label(Action,RowX+CapWidth+KeyGap,RowY+(RowHeight-ActionHeight)*.5f,ActionSize,RogueSelectionStyle::Ivory,ActionWidth,false,ActionHeight+2.f);
}
