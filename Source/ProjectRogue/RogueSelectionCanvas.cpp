#include "RogueHUD.h"
#include "RogueSelectionStyle.h"
#include "RogueBlessingLayout.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RoguePlayerController.h"
#include "RogueAudio.h"
#include "Engine/Canvas.h"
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
    const bool Compact=H<70.f;
    if(!Compact&&bEnabled)
    {
        Tint=bHover?FLinearColor(1.15f,1.10f,.95f,1):bSelected?FLinearColor(1.08f,1.02f,.89f,1):FLinearColor::White;
        if(Pressed)Tint=Tint*FLinearColor(.86f,.86f,.86f,1.f);
    }
    const FName ArtName=Compact?TEXT("Button"):TEXT("StonePanel");
    const float SourceInset=Compact?24.f:96.f,BorderSize=Compact?10.f:20.f;
    if(bFill){ArtFrame(ArtName,SourceInset,BorderSize,X,Y,W,H,Tint);return;}
    // Border-only overlays use the same measured original nine-slice. Skipping
    // its center preserves any icon, map preview or illustration already drawn.
    UTexture2D* Texture=UIArt.FindRef(ArtName);if(!Texture)return;
    const float Rail=BorderSize*(Compact?.55f:.64f);
    const float BX=FMath::Min(Rail,W*.22f),BY=FMath::Min(Rail,H*.22f);
    const float U=Compact?.10f:.20f,V=Compact?.24f:.20f;
    const FVector2D Origin=Compact?FVector2D(.009f,.17f):FVector2D::ZeroVector,Span=Compact?FVector2D(.982f,.61f):FVector2D(1,1);
    const float PX[]={X,X+BX,X+W-BX,X+W},PY[]={Y,Y+BY,Y+H-BY,Y+H};
    const float TX[]={0,U,1-U,1},TY[]={0,V,1-V,1};
    for(int32 Row=0;Row<3;++Row)for(int32 Col=0;Col<3;++Col)
    {
        if(Row==1&&Col==1)continue;
        FVector2D Start(TX[Col],TY[Row]),CellSpan(TX[Col+1]-TX[Col],TY[Row+1]-TY[Row]);
        if(!Compact&&Col==1&&Row!=1){Start.X=.225;CellSpan.X=.12;}
        ArtRegion(ArtName,Origin+Start*Span,CellSpan*Span,PX[Col],PY[Row],PX[Col+1]-PX[Col],PY[Row+1]-PY[Row],Tint);
    }
}

void ARogueHUD::SelectionPowerIcon(int32 Index,float X,float Y,float Size,bool bHover,bool bSelected,FLinearColor Accent)
{
    // Original card sockets are diamonds; preserve their full original icon
    // size and UV geometry rather than placing a smaller square over the art.
    DiamondPowerIcon(Index,X,Y,Size);
}

void ARogueHUD::SelectionChoiceHeader(const FString& Title,const FString& Detail)
{
    using namespace RogueSelectionStyle;
    ArtRegion(TEXT("BlessingHeader"),FVector2D(24.f/2171.f,140.f/724.f),FVector2D(2124.f/2171.f,368.f/724.f),
        RogueBlessingLayout::ChoiceCenterX-380.f,5,760,760.f*368.f/2124.f);
    float Size=27.f;
    while(Size>16.f&&(MeasureLineHeight(Size,true)>40.f||MeasureLabel(Title,Size,true)>550.f))Size-=.5f;
    Label(Title,RogueBlessingLayout::ChoiceCenterX,67.f-MeasureLineHeight(Size,true)*.5f,Size,Ivory,550,true,40,true);
    if(!Detail.IsEmpty())Label(Detail,RogueBlessingLayout::ChoiceCenterX,114.f-MeasureLineHeight(12.f)*.5f,12,Gold,550,true,26);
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
