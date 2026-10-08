#include "RogueHUD.h"
#include "RogueSelectionStyle.h"
#include "RogueBlessingLayout.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RoguePlayerController.h"
#include "RogueAudio.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "InputCoreTypes.h"
#include "UnrealClient.h"

void ARogueHUD::SelectionFrame(float X,float Y,float W,float H,bool bHover,bool bSelected,bool bEnabled,FLinearColor Accent,float Bevel,bool bFill)
{
    const bool Pressed=bEnabled&&bHover&&PlayerOwner&&PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton);
    FLinearColor Tint=!bEnabled?FLinearColor(.38f,.39f,.39f,.9f):bHover?FLinearColor(1.25f,1.13f,.84f,1):
        bSelected?FLinearColor(1.1f,1.f,.74f,1):FLinearColor::White;
    if(Pressed)Tint=Tint*FLinearColor(.86f,.86f,.86f,1.f);
    // Share the approved original artwork, not a substitute flat rectangle.
    // The complete 948:1659 painting keeps its diamond, laurels and foot intact.
    if(H>400.f&&FMath::IsNearlyEqual(W/H,4.f/7.f,.012f))
    {
        const bool Focus=bEnabled&&(bHover||bSelected);
        FLinearColor CardTint=Focus?FLinearColor(1.30f,1.16f,.90f,1.f):FLinearColor(.78f,.78f,.78f,1.f);
        if(Pressed)CardTint=CardTint*FLinearColor(.86f,.86f,.86f,1.f);
        ArtRegion(Focus?TEXT("BlessingHover"):TEXT("BlessingNeutral"),FVector2D::ZeroVector,FVector2D(1,1),X,Y,W,H,CardTint);
        return;
    }
    if(FMath::IsNearlyEqual(W,H,.5f))
    {
        const bool Owned=bEnabled&&Accent.R>Accent.B*1.7f;
        if(bFill)PixelIconFrame(X,Y,W,Owned);
        // The original painted selected frame is a separate silhouette. Its
        // hover/press/disabled tint remains visible even on warm owned frames.
        FLinearColor FrameTint=Tint*FMath::Lerp(FLinearColor::White,Accent,.35f);FrameTint.A=Tint.A;
        TalentFrame(false,Owned,bEnabled&&(bHover||bSelected),X,Y,W,FrameTint);
        return;
    }
    // Measured rails from the approved ability painting. Its black center is
    // live, so no baked gray panel can leak through. Corners remain square;
    // the Greek-key bands repeat at their native proportions instead of stretching.
    if(bFill)Rect(X,Y,W,H,FLinearColor::Black);
    UTexture2D* Texture=UIArt.FindRef(TEXT("BlessingNeutral"));if(!Texture)return;
    const float Edge=FMath::Min(H<70.f?6.f:12.f,FMath::Min(W,H)*.22f);
    const float Corner=Edge*1.35f;
    const auto Sample=[&](float SX,float SY,float SW,float SH,float DX,float DY,float DW,float DH)
    {ArtRegion(TEXT("BlessingNeutral"),FVector2D(SX/948.f,SY/1659.f),FVector2D(SW/948.f,SH/1659.f),DX,DY,DW,DH,Tint);};
    Sample(79,157,42,51,X,Y,Corner,Corner);
    Sample(829,157,42,51,X+W-Corner,Y,Corner,Corner);
    Sample(79,1496,42,51,X,Y+H-Corner,Corner,Corner);
    Sample(829,1496,42,51,X+W-Corner,Y+H-Corner,Corner,Corner);
    const float HorizontalStep=Edge*4.f,VerticalStep=Edge*3.f;
    for(float Offset=Corner;Offset<W-Corner;Offset+=HorizontalStep)
    {
        const float Length=FMath::Min(HorizontalStep,W-Corner-Offset),Fraction=Length/HorizontalStep;
        Sample(130,157,140*Fraction,51,X+Offset,Y,Length,Edge);
        Sample(130,1496,140*Fraction,51,X+Offset,Y+H-Edge,Length,Edge);
    }
    for(float Offset=Corner;Offset<H-Corner;Offset+=VerticalStep)
    {
        const float Length=FMath::Min(VerticalStep,H-Corner-Offset),Fraction=Length/VerticalStep;
        Sample(79,400,32,96*Fraction,X,Y+Offset,Edge,Length);
        Sample(838,400,32,96*Fraction,X+W-Edge,Y+Offset,Edge,Length);
    }
    if(bEnabled&&(bHover||bSelected))
        Border(X+Edge,Y+Edge,W-2*Edge,H-2*Edge,Pressed?RogueSelectionStyle::Bronze:RogueSelectionStyle::Gold,Pressed?2.f:1.f);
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
    // Draw independently sampled parts of the original painting. The red main
    // banner ends at source y416; the laurels continue at either side. Only a
    // meaningful subtitle draws the center's hanging plate (y416..508).
    const float Scale=Width/2124.f,Left=CenterX-Width*.5f;
    const auto Sample=[&](float SX,float SY,float SW,float SH)
    {
        ArtRegion(TEXT("BlessingHeader"),FVector2D(SX/2171.f,SY/724.f),FVector2D(SW/2171.f,SH/724.f),
            Left+(SX-24.f)*Scale,Top+(SY-140.f)*Scale,SW*Scale,SH*Scale);
    };
    Sample(24,140,2124,276);
    Sample(24,416,626,92);
    Sample(1518,416,630,92);
    if(bHasDetail)
    {
        const float PlateHeight=FMath::Max(92.f*Scale,(MeasureLineHeight(8.f)+4.f)*92.f/62.f);
        ArtRegion(TEXT("BlessingHeader"),FVector2D(650.f/2171.f,416.f/724.f),FVector2D(868.f/2171.f,92.f/724.f),
            Left+626.f*Scale,Top+276.f*Scale,868.f*Scale,PlateHeight);
        // Preserve the carved rim while keeping its reading surface black.
        // The separate plate must hold the minimum legible font even when a
        // narrow heading meets enlarged text. Never leave a populated plate blank.
        Rect(CenterX-Width*.178f,Top+276.f*Scale,Width*.356f,PlateHeight*62.f/92.f,FLinearColor::Black);
    }
    else
    {
        // The hanging plate interrupts the main bar's lower rail in the source.
        // Rejoin that shallow strip using the original lateral meander, so
        // removing the plate cannot leave a six-pixel step in the frame.
        for(float Offset=0.f;Offset<868.f;Offset+=160.f)
        {
            const float Length=FMath::Min(160.f,868.f-Offset);
            ArtRegion(TEXT("BlessingHeader"),FVector2D(480.f/2171.f,394.f/724.f),FVector2D(Length/2171.f,40.f/724.f),
                Left+(626.f+Offset)*Scale,Top+254.f*Scale,Length*Scale,40.f*Scale);
        }
    }
}

void ARogueHUD::MenuHeading(const FString& Title,const FString& Detail,float CenterX,float Top,float Width)
{
    const FString Subtitle=Detail.TrimStartAndEnd();
    const float Scale=Width/2124.f,TitleHeight=96.f*Scale;
    SelectionBannerArt(CenterX,Top,Width,!Subtitle.IsEmpty());
    float Size=29.f;
    while(Size>12.f&&(MeasureLineHeight(Size,true)>TitleHeight||MeasureLabel(Title,Size,true)>Width*.70f-2.f))Size-=.5f;
    Label(Title,CenterX,Top+174.f*Scale-MeasureLineHeight(Size,true)*.5f,Size,RogueSelectionStyle::Ivory,Width*.70f,true,TitleHeight,true);
    if(!Subtitle.IsEmpty())
    {
        float DetailSize=12.f;
        const float PlateHeight=FMath::Max(92.f*Scale,(MeasureLineHeight(8.f)+4.f)*92.f/62.f);
        const float DetailWidth=Width*.34f,DetailHeight=PlateHeight*62.f/92.f-2.f;
        while(DetailSize>8.f&&(MeasureLineHeight(DetailSize)>DetailHeight||MeasureLabel(Subtitle,DetailSize)>DetailWidth-2.f))DetailSize-=.5f;
        Label(Subtitle,CenterX,Top+276.f*Scale+PlateHeight*31.f/92.f-MeasureLineHeight(DetailSize)*.5f,DetailSize,RogueSelectionStyle::Gold,DetailWidth,true,DetailHeight);
    }
}

void ARogueHUD::SelectionDiamondFrame(float X,float Y,float Size,bool bSelected)
{
    UTexture2D* Texture=UIArt.FindRef(TEXT("BlessingNeutral"));if(!Texture||!Texture->GetResource())return;
    const FVector2D Points[]={FVector2D(.5,0),FVector2D(1,.5),FVector2D(.5,1),FVector2D(0,.5)};
    const FVector2D Cell(314.f/948.f,12.f/1659.f),Span(322.f/948.f,322.f/1659.f);
    const FLinearColor Tint=bSelected?FLinearColor(1.3f,1.16f,.9f,1):FLinearColor(.82f,.82f,.76f,1);
    TArray<FCanvasUVTri> Triangles;
    for(int32 I=0;I<4;++I)
    {
        FCanvasUVTri Tri;
        Tri.V0_Pos=UIOrigin+(FVector2D(X,Y)+FVector2D(.5,.5)*Size)*UIScale;
        Tri.V1_Pos=UIOrigin+(FVector2D(X,Y)+Points[I]*Size)*UIScale;
        Tri.V2_Pos=UIOrigin+(FVector2D(X,Y)+Points[(I+1)%4]*Size)*UIScale;
        Tri.V0_UV=Cell+FVector2D(.5,.5)*Span;Tri.V1_UV=Cell+Points[I]*Span;Tri.V2_UV=Cell+Points[(I+1)%4]*Span;
        Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Tint;Triangles.Add(Tri);
    }
    FCanvasTriangleItem Item(Triangles,Texture->GetResource());Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
}

FName ARogueHUD::CursorHitAt(FVector2D ScreenPosition) const
{
    const FHUDHitBox* Hit=GetHitBoxAtCoordinates(ScreenPosition,true);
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
    if(X<0||Y<0||X>=Canvas->SizeX||Y>=Canvas->SizeY)return;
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
    const float Pixel=FMath::Clamp(FMath::RoundToFloat(FMath::Min(Canvas->SizeX/960.f,Canvas->SizeY/600.f)),1.f,3.f);
    const float OriginX=FMath::RoundToFloat(X)-(Held||Hand?2.f*Pixel:0.f),OriginY=FMath::RoundToFloat(Y);
    for(int32 Row=0;Row<Height;++Row)for(int32 Column=0;Rows[Row][Column];++Column)
    {
        const ANSICHAR C=Rows[Row][Column];if(C==' ')continue;
        const FLinearColor Color=C=='o'?RogueSelectionStyle::Shadow:C=='b'?RogueSelectionStyle::Bronze:RogueSelectionStyle::Ivory;
        DrawRect(Color,OriginX+Column*Pixel,OriginY+Row*Pixel,Pixel,Pixel);
    }
}
