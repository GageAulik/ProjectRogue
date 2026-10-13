#include "RogueHUD.h"
#include "RogueSelectionStyle.h"
#include "RogueBlessingLayout.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RoguePlayerController.h"
#include "RogueAudio.h"
#include "RogueSettings.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "InputCoreTypes.h"
#include "UnrealClient.h"

void ARogueHUD::SelectionFrame(float X,float Y,float W,float H,bool bHover,bool bSelected,bool bEnabled,FLinearColor Accent,float Bevel,bool bFill)
{
    // Compatibility for existing choice callers; new menu/control code names
    // its role explicitly, so a coincidental tall panel cannot become a card.
    const ERogueUIFrameRole FrameRole=RogueUITheme::IsProtectedPowerCard(W,H)?ERogueUIFrameRole::ProtectedPowerCard:
        FMath::IsNearlyEqual(W,H,.5f)?ERogueUIFrameRole::Slot:H<=72.f?ERogueUIFrameRole::Button:ERogueUIFrameRole::Panel;
    ThemeFrame(FrameRole,X,Y,W,H,bHover,bSelected,bEnabled,Accent,bFill);
}

void ARogueHUD::ThemeFrame(ERogueUIFrameRole FrameRole,float X,float Y,float W,float H,bool bHover,bool bSelected,bool bEnabled,FLinearColor Accent,bool bFill,FLinearColor ArtTint)
{
    if(W<=0||H<=0||UIScale<=0)return;
    const bool Focus=bEnabled&&(bHover||bSelected);
    const bool Pressed=bEnabled&&bHover&&PlayerOwner&&PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton);
    FLinearColor Tint=!bEnabled?FLinearColor(.40f,.41f,.40f,.92f):Focus?FLinearColor(1.10f,1.07f,.98f,1):FLinearColor::White;
    if(Pressed)Tint=Tint*FLinearColor(.78f,.78f,.78f,1);
    Tint=Tint*ArtTint;
    const auto Snap=[&](float Position,float Origin){return (FMath::RoundToFloat(Origin+Position*UIScale)-Origin)/UIScale;};
    const auto Source=[&](FName Name,FVector2D UV,FVector2D Span,float DX,float DY,float DW,float DH)
    {
        const float Left=Snap(DX,UIOrigin.X),Top=Snap(DY,UIOrigin.Y);
        const float Right=Snap(DX+DW,UIOrigin.X),Bottom=Snap(DY+DH,UIOrigin.Y);
        ArtRegion(Name,UV,Span,Left,Top,Right-Left,Bottom-Top,Tint);
    };
    const auto Fill=[&](float DX,float DY,float DW,float DH,FLinearColor Color)
    {
        const float Left=FMath::RoundToFloat(UIOrigin.X+DX*UIScale),Top=FMath::RoundToFloat(UIOrigin.Y+DY*UIScale);
        const float Right=FMath::RoundToFloat(UIOrigin.X+(DX+DW)*UIScale),Bottom=FMath::RoundToFloat(UIOrigin.Y+(DY+DH)*UIScale);
        if(Right>Left&&Bottom>Top)DrawRect(Color*ArtTint,Left,Top,Right-Left,Bottom-Top);
    };
    const auto Rim=[&](float DX,float DY,float DW,float DH,float Edge,FLinearColor Color)
    {
        Fill(DX,DY,DW,Edge,Color);Fill(DX,DY+DH-Edge,DW,Edge,Color);
        Fill(DX,DY+Edge,Edge,DH-Edge*2,Color);Fill(DX+DW-Edge,DY+Edge,Edge,DH-Edge*2,Color);
    };
    if(FrameRole==ERogueUIFrameRole::ProtectedPowerCard)
    {
        // Preserve the complete approved 948:1659 painting and its old states.
        FLinearColor CardTint=Focus?FLinearColor(1.30f,1.16f,.90f,1.f):FLinearColor(.78f,.78f,.78f,1.f);
        if(Pressed)CardTint=CardTint*FLinearColor(.86f,.86f,.86f,1.f);
        ArtRegion(Focus?TEXT("BlessingHover"):TEXT("BlessingNeutral"),FVector2D::ZeroVector,FVector2D(1,1),X,Y,W,H,CardTint*ArtTint);
        return;
    }
    if(FrameRole==ERogueUIFrameRole::Menu)
    {
        const FBox2D Bounds=RogueUITheme::Fit(RogueUITheme::Menu,X,Y,W,H);
        const FVector2D Size=Bounds.GetSize();
        if(bFill)Fill(Bounds.Min.X+Size.X*.038f,Bounds.Min.Y+Size.Y*.045f,Size.X*.924f,Size.Y*.912f,RogueSelectionStyle::PanelFill);
        Source(TEXT("ThemePanelFrame"),RogueUITheme::Menu.UV(),RogueUITheme::Menu.Span(),Bounds.Min.X,Bounds.Min.Y,Size.X,Size.Y);
        return;
    }
    if(FrameRole==ERogueUIFrameRole::TraitDiamond)
    {
        const FBox2D Bounds=RogueUITheme::Fit(RogueUITheme::Trait,X,Y,W,H);
        const FVector2D Size=Bounds.GetSize();
        if(bFill)
        {
            // Upright icon is a separate layer. Only the neutral well is a
            // diamond; no rarity color or clipped power-card ornament is used.
            const int32 Rows=FMath::Max(1,FMath::RoundToInt(Size.Y*UIScale));
            for(int32 Row=0;Row<Rows;++Row)
            {
                const float Half=Size.X*.5f*(1.f-FMath::Abs((Row+.5f)/Rows*2.f-1.f));
                Fill(Bounds.GetCenter().X-Half,Bounds.Min.Y+Row/UIScale,Half*2,1.f/UIScale,RogueSelectionStyle::PanelFill);
            }
        }
        Source(TEXT("ThemeTraitDiamond"),RogueUITheme::Trait.UV(),RogueUITheme::Trait.Span(),Bounds.Min.X,Bounds.Min.Y,Size.X,Size.Y);
        return;
    }
    if(FrameRole==ERogueUIFrameRole::Slot)
    {
        const FBox2D Bounds=RogueUITheme::Fit(RogueUITheme::Slot,X,Y,W,H);
        const FVector2D Size=Bounds.GetSize();
        if(bFill)Fill(Bounds.Min.X+Size.X*.04f,Bounds.Min.Y+Size.Y*.04f,Size.X*.92f,Size.Y*.92f,RogueSelectionStyle::PanelFill);
        Source(TEXT("ThemeEquipmentSlot"),RogueUITheme::Slot.UV(),RogueUITheme::Slot.Span(),Bounds.Min.X,Bounds.Min.Y,Size.X,Size.Y);
        // A generic selected icon uses the same integrated rim. Gear callers
        // replace this with their actual rarity after drawing the glyph.
        if(Focus)ThemeSlotRim(X,Y,FMath::Min(W,H),Accent,true);
        return;
    }
    if(FrameRole==ERogueUIFrameRole::Button&&W>=H*1.4f&&H>=26.f)
    {
        // The side diamonds/endcaps keep uniform scale. Only the plain dark
        // middle and its straight rails adapt to the label's required width.
        const float Cap=154.f*H/231.f;
        if(bFill)Fill(X+Cap*.74f,Y+H*.16f,W-Cap*1.48f,H*.69f,RogueSelectionStyle::PanelFill);
        Source(TEXT("ThemeButtonFrame"),FVector2D(217.f/2001.f,274.f/786.f),FVector2D(154.f/2001.f,231.f/786.f),X,Y,Cap,H);
        Source(TEXT("ThemeButtonFrame"),FVector2D(371.f/2001.f,274.f/786.f),FVector2D(1258.f/2001.f,231.f/786.f),X+Cap,Y,W-Cap*2,H);
        Source(TEXT("ThemeButtonFrame"),FVector2D(1629.f/2001.f,274.f/786.f),FVector2D(154.f/2001.f,231.f/786.f),X+W-Cap,Y,Cap,H);
        if(Focus)
        {
            const float Inset=FMath::Min(H*.13f,6.f);
            Rim(X+Cap*.72f,Y+Inset,W-Cap*1.44f,H-Inset*2,1.f/UIScale,Pressed?RogueSelectionStyle::Bronze:RogueSelectionStyle::Gold);
        }
        return;
    }
    // Compact panels derive their quiet straight rails from undecorated source
    // spans only. Button endcap diamonds overlap its vertical rails, so those
    // are deliberately not reused; the slot's long plain sides supply them.
    // Small tracks/keycaps retain a one- or two-pixel inner rim.
    if(bFill)Fill(X,Y,W,H,RogueSelectionStyle::PanelFill);
    const float Edge=FMath::Min(FMath::Clamp(FMath::Min(W,H)*.06f,1.5f,4.f),FMath::Min(W,H)*.2f);
    Rim(X,Y,W,H,Edge,RogueSelectionStyle::Rail);
    Source(TEXT("ThemeButtonFrame"),FVector2D(400.f/2001.f,283.f/786.f),FVector2D(1200.f/2001.f,33.f/786.f),X+Edge,Y,W-Edge*2,Edge);
    Source(TEXT("ThemeButtonFrame"),FVector2D(400.f/2001.f,473.f/786.f),FVector2D(1200.f/2001.f,25.f/786.f),X+Edge,Y+H-Edge,W-Edge*2,Edge);
    Source(TEXT("ThemeEquipmentSlot"),FVector2D(127.f/1254.f,330.f/1254.f),FVector2D(65.f/1254.f,600.f/1254.f),X,Y+Edge,Edge,H-Edge*2);
    Source(TEXT("ThemeEquipmentSlot"),FVector2D(1065.f/1254.f,330.f/1254.f),FVector2D(66.f/1254.f,600.f/1254.f),X+W-Edge,Y+Edge,Edge,H-Edge*2);
    if(Focus)Rim(X+Edge,Y+Edge,W-Edge*2,H-Edge*2,1.f/UIScale,Pressed?RogueSelectionStyle::Bronze:RogueSelectionStyle::Gold);
}

void ARogueHUD::ThemeSlotRim(float X,float Y,float Size,FLinearColor Rarity,bool bFocused)
{
    if(Size<=0||UIScale<=0)return;
    const FBox2D Bounds=RogueUITheme::Fit(RogueUITheme::Slot,X,Y,Size,Size);
    const float Inset=Size*RogueUITheme::SlotRimInset;
    // Focus strengthens the same hue and position. It never adds a second
    // external border, chevrons or a misleading equipped/rarity state.
    FLinearColor Color=bFocused?Rarity*FLinearColor(1.20f,1.20f,1.20f,1):Rarity;
    Color.A=Rarity.A;
    const float Thickness=(bFocused?2.f:1.f)/UIScale;
    const auto Fill=[&](float A,float B,float W,float H)
    {
        const float L=FMath::RoundToFloat(UIOrigin.X+A*UIScale),T=FMath::RoundToFloat(UIOrigin.Y+B*UIScale);
        const float R=FMath::RoundToFloat(UIOrigin.X+(A+W)*UIScale),D=FMath::RoundToFloat(UIOrigin.Y+(B+H)*UIScale);
        DrawRect(Color,L,T,FMath::Max(0.f,R-L),FMath::Max(0.f,D-T));
    };
    const float L=Bounds.Min.X+Inset,T=Bounds.Min.Y+Inset,W=Bounds.GetSize().X-Inset*2,H=Bounds.GetSize().Y-Inset*2;
    Fill(L,T,W,Thickness);Fill(L,T+H-Thickness,W,Thickness);
    Fill(L,T+Thickness,Thickness,H-Thickness*2);Fill(L+W-Thickness,T+Thickness,Thickness,H-Thickness*2);
}

void ARogueHUD::TraitDiamondFrame(float X,float Y,float Size,bool bFocused)
{
    ThemeFrame(ERogueUIFrameRole::TraitDiamond,X,Y,Size,Size,false,bFocused);
}

void ARogueHUD::SelectionPowerIcon(int32 Index,float X,float Y,float Size,bool bHover,bool bSelected,FLinearColor Accent)
{
    // Original card sockets are diamonds; preserve their full original icon
    // size and UV geometry rather than placing a smaller square over the art.
    DiamondPowerIcon(Index,X,Y,Size);
}

void ARogueHUD::SelectionChoiceHeader(const FString& Title,const FString& Detail)
{
    MenuHeading(Title,Detail,RogueBlessingLayout::ChoiceCenterX,5.f,760.f);
}

void ARogueHUD::SelectionBannerArt(float CenterX,float Top,float Width,bool bHasDetail)
{
    // Revised pixel banner: complete swords, leaves and pennants, with its own
    // measured crop. The former banner's crop/text constants do not apply.
    const auto& Region=RogueUITheme::Banner;
    ArtRegion(TEXT("ThemeMenuBanner"),Region.UV(),Region.Span(),CenterX-Width*.5f,Top,
        Width,Width*Region.Pixels.Height()/Region.Pixels.Width());
}

void ARogueHUD::MenuHeading(const FString& Title,const FString& Detail,float CenterX,float Top,float Width)
{
    const FString Subtitle=Detail.TrimStartAndEnd();
    const float Scale=Width/2117.f,TitleHeight=124.f*Scale;
    SelectionBannerArt(CenterX,Top,Width,!Subtitle.IsEmpty());
    float Size=29.f;
    while(Size>12.f&&(MeasureLineHeight(Size,true)>TitleHeight||MeasureLabel(Title,Size,true)>Width*.60f-2.f))Size-=.5f;
    Label(Title,CenterX,Top+180.f*Scale-MeasureLineHeight(Size,true)*.5f,Size,RogueSelectionStyle::Ivory,Width*.60f,true,TitleHeight,true);
    if(!Subtitle.IsEmpty())
    {
        // The live subtitle sits below the central rail, between the complete
        // hanging end ornaments; it needs no second plaque.
        float DetailSize=11.f;
        const float DetailWidth=Width*.60f;
        while(DetailSize>8.f&&MeasureLabel(Subtitle,DetailSize)>DetailWidth-2.f)DetailSize-=.5f;
        const float DetailHeight=MeasureLineHeight(DetailSize)+2.f;
        Label(Subtitle,CenterX,Top+327.f*Scale,DetailSize,RogueSelectionStyle::Gold,DetailWidth,true,DetailHeight);
    }
}

void ARogueHUD::SelectionDiamondFrame(float X,float Y,float Size,bool bSelected)
{
    TraitDiamondFrame(X,Y,Size,bSelected);
}

FName ARogueHUD::CursorHitAt(FVector2D ScreenPosition) const
{
    const FHUDHitBox* Hit=GetHitBoxAtScreenCoordinates(ScreenPosition,true);
    if(!Hit)return NAME_None;
    const FName Id=Hit->GetName();
    return RogueSelectionStyle::IsActionableHit(Id)?Id:NAME_None;
}

bool ARogueHUD::IsCursorUndoTarget(FName Hit) const
{
    if(Hit.IsNone())return false;
    const FString Name=Hit.ToString();const auto* Game=Mode();const auto* Progression=Profile();
    if(Name.StartsWith(TEXT("Talent"))&&Name.Mid(6).IsNumeric()&&Game&&Progression&&
       Game->Phase==ERoguePhase::Preparation&&!Game->bRunOverviewOpen&&!bConfirmRespec)
    {
        const auto& Talents=URogueProgression::GetTalents();const int32 Index=FCString::Atoi(*Name.Mid(6));
        return Talents.IsValidIndex(Index)&&Progression->GetTalentRank(Talents[Index].Id)>0;
    }
    return Name.StartsWith(TEXT("Gear"))||Name.StartsWith(TEXT("Equipped"))||Name.StartsWith(TEXT("Inventory"));
}

void ARogueHUD::HandlePointerFeedback()
{
    if(!PlayerOwner||!PlayerOwner->bShowMouseCursor)return;
    float X,Y;if(!PlayerOwner->GetMousePosition(X,Y))return;
    const FName Hit=CursorHitAt(FVector2D(X,Y));
    if(!Hit.IsNone()&&PlayerOwner->WasInputKeyJustPressed(EKeys::LeftMouseButton))FRogueAudio::Play(this,TEXT("UIClick"));
    if(IsCursorUndoTarget(Hit)&&PlayerOwner->WasInputKeyJustPressed(EKeys::RightMouseButton))FRogueAudio::Play(this,TEXT("UIUndo"));
}

void ARogueHUD::DrawCustomCursor()
{
    if(!Canvas||!PlayerOwner||(!PlayerOwner->bShowMouseCursor&&CursorAuditState<=0))return;
    if(CursorAuditState<=0&&GEngine&&GEngine->GameViewport&&GEngine->GameViewport->Viewport&&!GEngine->GameViewport->Viewport->HasFocus())return;
    float X,Y;
    if(CursorAuditState>0){X=CursorAuditPosition.X;Y=CursorAuditPosition.Y;}
    else if(!PlayerOwner->GetMousePosition(X,Y))return;
    const FVector2D CanvasPosition=ScreenToCanvas(FVector2D(X,Y));
    if(CanvasPosition.X<0||CanvasPosition.Y<0||CanvasPosition.X>=Canvas->SizeX||CanvasPosition.Y>=Canvas->SizeY)return;
    const FName Hit=CursorHitAt(FVector2D(X,Y));
    const FVector2D Position(X,Y);
    // A new screen beneath a stationary pointer does not produce hover spam.
    // Moving into an actionable target emits exactly one immediate short tick.
    if(CursorAuditState<=0&&bCursorHoverPrimed&&Hit!=CursorHover&&!Hit.IsNone()&&!Position.Equals(CursorLastPosition,.25f))
        FRogueAudio::Play(this,TEXT("UIHover"));
    CursorHover=Hit;CursorLastPosition=Position;bCursorHoverPrimed=true;
    const bool Held=CursorAuditState>0?CursorAuditState==3:PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton)||PlayerOwner->IsInputKeyDown(EKeys::RightMouseButton);
    const bool Hand=CursorAuditState>0?CursorAuditState==2:!Hit.IsNone();
    CursorDrawState=Held?3:Hand?2:1;CursorDrawFrame=GFrameCounter;
    // Original 20-pixel ivory/bronze art. Every state aligns its upper fingertip
    // to the same hotspot; manual aim always receives the real mouse coordinate.
    static const ANSICHAR* PointerRows[]={
        "o                   ","oo                  ","oio                 ","oiio                ","oiiio               ",
        "oiiiio              ","oiiiiio             ","oiiiiiio            ","oiiiiiiio           ","oiiiiiiiio          ",
        "oiiiibbbboo         ","oiibbooooo          ","oiboo               ","obobbo              ","oo obbo             ",
        "o   obbo            ","     obo            ","      oo            "};
    static const ANSICHAR* HandRows[]={
        "  oo                "," oii ooo            "," oii oiooo          "," oii oiioioo        "," oii oiioiioo       ",
        " oiiiiiioiiio       "," oiiiiiioiiio       "," oiiiiiiiiiio       ","oooiiiiiiiiio       ","oibiiiiiiibbo       ",
        "oiiiiiiiiibbo       "," oiiiiiiibbbo       ","  oiiiiibbbbo       ","   oiiibbbbo        ","   obbbbbbo         ",
        "   ooooooo          "};
    static const ANSICHAR* GraspRows[]={
        "  oooooooo          "," oiiiiiibboo        ","oiiioiiibbbbo       ","oiiioiiibbbbo       ","oiiiiiiibbbbo       ",
        "oiiiiiiibbbbo       "," oiiiiiiibbbo       "," oiiiiiiibbbo       ","  oiiiiibbbbo       ","   oiiibbbbo        ",
        "   obbbbbbo         ","   ooooooo          "};
    const ANSICHAR** Rows=Held?GraspRows:Hand?HandRows:PointerRows;
    const int32 Height=Held?UE_ARRAY_COUNT(GraspRows):Hand?UE_ARRAY_COUNT(HandRows):UE_ARRAY_COUNT(PointerRows);
    const URogueSettings* Preferences=Settings();
    const float CursorScale=Preferences&&FMath::IsFinite(Preferences->CursorScale)?FMath::Clamp(Preferences->CursorScale,.75f,2.f):1.f;
    const float Pixel=FMath::Clamp(FMath::RoundToFloat(FMath::Min(Canvas->SizeX/960.f,Canvas->SizeY/600.f)),1.f,3.f)*CursorScale;
    const float OriginX=FMath::RoundToFloat(CanvasPosition.X)-(Held||Hand?2.f*Pixel:0.f),OriginY=FMath::RoundToFloat(CanvasPosition.Y);
    // Scale only the authored silhouette around its unchanged fingertip. Round
    // each cell's boundaries so fractional size preferences stay crisp and do
    // not shift the real mouse coordinate used by hit testing and manual aim.
    const auto DrawPixel=[&](int32 Column,int32 Row,FLinearColor Color)
    {
        const float Left=FMath::RoundToFloat(OriginX+Column*Pixel),Top=FMath::RoundToFloat(OriginY+Row*Pixel);
        const float Right=FMath::RoundToFloat(OriginX+(Column+1)*Pixel),Bottom=FMath::RoundToFloat(OriginY+(Row+1)*Pixel);
        if(Right>Left&&Bottom>Top)DrawRect(Color,Left,Top,Right-Left,Bottom-Top);
    };
    if(Preferences&&Preferences->bHighlightCursor)
    {
        int32 Width=0;for(int32 Row=0;Row<Height;++Row)Width=FMath::Max(Width,FCStringAnsi::Strlen(Rows[Row]));
        const auto Occupied=[&](int32 Column,int32 Row)
        {return Row>=0&&Row<Height&&Column>=0&&Column<FCStringAnsi::Strlen(Rows[Row])&&Rows[Row][Column]!=' ';};
        // A quiet two-tone stepped silhouette stays visible over both lava and
        // black panels. Each halo cell is drawn once, avoiding stacked opacity.
        for(int32 Row=-2;Row<Height+2;++Row)for(int32 Column=-2;Column<Width+2;++Column)
        {
            if(Occupied(Column,Row))continue;
            int32 Distance=3;
            for(int32 DY=-2;DY<=2;++DY)for(int32 DX=-2;DX<=2;++DX)
                if(Occupied(Column+DX,Row+DY))Distance=FMath::Min(Distance,FMath::Max(FMath::Abs(DX),FMath::Abs(DY)));
            if(Distance<=2)DrawPixel(Column,Row,Distance==1?FLinearColor(.98f,.85f,.51f,.78f):FLinearColor(0,0,0,.72f));
        }
    }
    for(int32 Row=0;Row<Height;++Row)for(int32 Column=0;Rows[Row][Column];++Column)
    {
        const ANSICHAR C=Rows[Row][Column];if(C==' ')continue;
        const FLinearColor Color=C=='o'?RogueSelectionStyle::Shadow:C=='b'?RogueSelectionStyle::Bronze:RogueSelectionStyle::Ivory;
        DrawPixel(Column,Row,Color);
    }
}
