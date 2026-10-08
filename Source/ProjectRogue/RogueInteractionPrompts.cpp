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
    if(Game->bInSanctuary)
    {
        // Lobby navigation stays in the world; only the current action occupies
        // the bottom safe area. Anchor this row to the actual viewport so an
        // ultrawide display does not change its center or bottom clearance.
        const auto* Controller=Cast<ARoguePlayerController>(PlayerOwner);
        const FString Key=Controller?Controller->GetInteractionGlyph():ARoguePlayerController::GetInteractKey().GetDisplayName().ToString();
        constexpr float KeyGap=12.f;
        float Size=17.f;
        const float MaximumWidth=FMath::Min(900.f,(Canvas->SizeX-64.f)/UIScale);
        while(Size>11.f&&MeasureLabel(Key,Size)+KeyGap+MeasureLabel(Prompt.Action,Size)>MaximumWidth) Size-=.5f;
        const float KeyWidth=MeasureLabel(Key,Size),ActionWidth=MeasureLabel(Prompt.Action,Size);
        const float RowWidth=KeyWidth+KeyGap+ActionWidth,Height=MeasureLineHeight(Size);
        const float Center=(Canvas->SizeX*.5f-UIOrigin.X)/UIScale;
        const float BottomClearance=FMath::Clamp(Canvas->SizeY*(64.f/1080.f),42.f,96.f);
        const float Y=(Canvas->SizeY-BottomClearance-UIOrigin.Y)/UIScale-Height;
        const float X=Center-RowWidth*.5f;
        Label(Key,X+1.f,Y+1.f,Size,FLinearColor(0,0,0,.9f),KeyWidth+2.f,false,Height+2.f);
        Label(Prompt.Action,X+KeyWidth+KeyGap+1.f,Y+1.f,Size,FLinearColor(0,0,0,.9f),ActionWidth+2.f,false,Height+2.f);
        Label(Key,X,Y,Size,RogueSelectionStyle::Gold,KeyWidth+2.f,false,Height+2.f);
        Label(Prompt.Action,X+KeyWidth+KeyGap,Y,Size,RogueSelectionStyle::Ivory,ActionWidth+2.f,false,Height+2.f);
        return;
    }
    FVector2D FootPixel,AnchorPixel;
    if(!PlayerOwner->ProjectWorldLocationToScreen(Prompt.WorldPosition,FootPixel,false) ||
        !PlayerOwner->ProjectWorldLocationToScreen(Prompt.WorldAnchor,AnchorPixel,false)) return;
    // A partially visible tall prop can keep its label inside the safe viewport,
    // but an offscreen object must not leave a detached interaction instruction.
    if(FootPixel.X<0 || FootPixel.Y<0 || FootPixel.X>Canvas->SizeX || FootPixel.Y>Canvas->SizeY) return;
    const FVector2D Anchor=(AnchorPixel-UIOrigin)/UIScale;
    const FString Key=ARoguePlayerController::GetInteractKey().GetDisplayName().ToString();
    const FString Action=Prompt.Action;
    float NameSize=15.f,ActionSize=14.f;
    constexpr float Padding=16.f,VerticalPadding=12.f,RowGap=6.f,KeyGap=10.f,MinimumWidth=230.f,MaximumWidth=380.f;
    while(NameSize>10.f && MeasureLabel(Prompt.ObjectName,NameSize,true)>MaximumWidth-Padding*2.f) NameSize-=.5f;
    while(ActionSize>10.f && MeasureLabel(Action,ActionSize)+MeasureLabel(Key,ActionSize)+KeyGap>MaximumWidth-Padding*2.f) ActionSize-=.5f;
    const float NameHeight=MeasureLineHeight(NameSize,true),ActionHeight=MeasureLineHeight(ActionSize);
    const float KeyWidth=MeasureLabel(Key,ActionSize),ActionWidth=MeasureLabel(Action,ActionSize),RowWidth=KeyWidth+KeyGap+ActionWidth;
    const float Width=FMath::Clamp(FMath::Max(MeasureLabel(Prompt.ObjectName,NameSize,true),RowWidth)+Padding*2.f+4.f,MinimumWidth,MaximumWidth);
    const float Height=NameHeight+ActionHeight+VerticalPadding*2.f+RowGap;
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
    // The shared outer frame protects the compact reading surface. The key and
    // action form one centered text row, without a separate ornamental keycap.
    SelectionFrame(X,Y,Width,Height,false,false,true,RogueSelectionStyle::Bronze,3.f);
    Label(Prompt.ObjectName,X+Width*.5f,Y+VerticalPadding,NameSize,RogueSelectionStyle::Ivory,Width-Padding*2.f,true,NameHeight+1.f,true);
    const float ActionY=Y+VerticalPadding+NameHeight+RowGap,RowX=X+(Width-RowWidth)*.5f;
    Label(Key,RowX,ActionY,ActionSize,RogueSelectionStyle::Gold,KeyWidth+2.f,false,ActionHeight+1.f);
    Label(Action,RowX+KeyWidth+KeyGap,ActionY,ActionSize,RogueSelectionStyle::Muted,ActionWidth+2.f,false,ActionHeight+1.f);
}
