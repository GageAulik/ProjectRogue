#include "RogueHUD.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueDivinity.h"
#include "RogueExpedition.h"
#include "RogueMinimap.h"
#include "RogueWorldProjection.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueSettings.h"
#include "RogueSelectionStyle.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "RenderUtils.h"
#include "RogueCanvasClip.h"

namespace RogueWayfarerUI
{
    const FLinearColor Ivory(.93f,.89f,.78f,1),Gold(.84f,.65f,.32f,1),Muted(.59f,.63f,.61f,1);
    const FIntRect SymbolRects[]={{76,777,205,990},{288,781,474,989},{535,782,724,987},
        {791,782,977,987},{1045,789,1181,985},{1280,779,1446,987}};
}

bool ARogueHUD::HasWayfarerArt() const
{
    return UIArt.FindRef(TEXT("WayfarerSymbols"))&&UIArt.FindRef(TEXT("WolfRelics"))&&
        UIArt.FindRef(TEXT("TalentWolf"))&&UIArt.FindRef(TEXT("TreeWolf"));
}

void ARogueHUD::WayfarerRegion(const FIntRect& Region,float X,float Y,float W,float H,FLinearColor Tint)
{
    ArtRegion(TEXT("WayfarerSymbols"),FVector2D(Region.Min.X/1536.,Region.Min.Y/1024.),
        FVector2D(Region.Width()/1536.,Region.Height()/1024.),X,Y,W,H,Tint);
}

void ARogueHUD::WayfarerTexturedWell(UTexture2D* Texture,const FIntRect& Source,const TArray<FVector2D>& Contour,FLinearColor Tint,float Fraction)
{
    if(!Canvas||Contour.Num()<3||Fraction<=0.f) return;
    FBox2D Bounds(ForceInit);for(const FVector2D& P:Contour) Bounds+=P;
    const FVector2D Size=Bounds.GetSize();
    if(Size.X<=0||Size.Y<=0) return;
    // Intersect the actual well shape with the progress edge. UVs remain tied
    // to the full well, so the texture reveals rather than shrinking as it fills.
    const double Edge=Bounds.Min.X+Size.X*FMath::Clamp(Fraction,0.f,1.f);
    TArray<FVector2D> Points;
    for(int32 I=0;I<Contour.Num();++I)
    {
        const FVector2D A=Contour[I],B=Contour[(I+1)%Contour.Num()];
        const bool InsideA=A.X<=Edge,InsideB=B.X<=Edge;
        if(InsideA) Points.Add(A);
        if(InsideA!=InsideB) Points.Add(A+(B-A)*((Edge-A.X)/(B.X-A.X)));
    }
    if(Points.Num()<3) return;
    const bool bTextured=Texture&&Texture->GetResource();
    const FVector2D TextureSize=bTextured?FVector2D(Texture->GetSizeX(),Texture->GetSizeY()):FVector2D(1,1);
    const auto UV=[&](const FVector2D& P)
    {
        return bTextured?FVector2D((Source.Min.X+(P.X-Bounds.Min.X)/Size.X*Source.Width())/TextureSize.X,
            (Source.Min.Y+(P.Y-Bounds.Min.Y)/Size.Y*Source.Height())/TextureSize.Y):FVector2D::ZeroVector;
    };
    TArray<FCanvasUVTri> Triangles;
    for(int32 I=1;I<Points.Num()-1;++I)
    {
        FCanvasUVTri T;
        T.V0_Pos=UIOrigin+Points[0]*UIScale;T.V1_Pos=UIOrigin+Points[I]*UIScale;T.V2_Pos=UIOrigin+Points[I+1]*UIScale;
        T.V0_UV=UV(Points[0]);T.V1_UV=UV(Points[I]);T.V2_UV=UV(Points[I+1]);
        T.V0_Color=T.V1_Color=T.V2_Color=Tint;Triangles.Add(T);
    }
    FCanvasTriangleItem Item(Triangles,bTextured?Texture->GetResource():GWhiteTexture);
    Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
}

void ARogueHUD::WayfarerProgressBar(float X,float Y,float W,float H,float Fraction)
{
    if(W<=0||H<=0) return;
    // Keep the pointed bronze ends in proportion. Only the straight rails
    // stretch across the XP track or the shorter objective track.
    const float S=H/64.f,Cap=50.f*S;
    const float Left=X+35.f*S,Right=X+W-35.f*S,Top=Y+13.f*S,Bottom=Y+49.f*S,Bevel=12.f*S;
    const TArray<FVector2D> Contour={FVector2D(Left+Bevel,Top),FVector2D(Right-Bevel,Top),
        FVector2D(Right,Top+Bevel),FVector2D(Right,Bottom-Bevel),FVector2D(Right-Bevel,Bottom),
        FVector2D(Left+Bevel,Bottom),FVector2D(Left,Bottom-Bevel),FVector2D(Left,Top+Bevel)};
    WayfarerTexturedWell(nullptr,FIntRect(),Contour,RogueSelectionStyle::PanelFill);
    WayfarerTexturedWell(ChronicleMeters,FIntRect(930,224,1340,267),Contour,FLinearColor(.65f,.76f,.72f,1));
    WayfarerTexturedWell(ChronicleMeters,FIntRect(820,454,1485,513),Contour,FLinearColor(.56f,.83f,.73f,1),Fraction);
    WayfarerRegion(FIntRect(1024,549,1074,613),X,Y,Cap,H);
    WayfarerRegion(FIntRect(1470,549,1520,613),X+W-Cap,Y,Cap,H);
    WayfarerRegion(FIntRect(1074,549,1470,563),X+Cap,Y,W-Cap*2,14*S);
    WayfarerRegion(FIntRect(1074,598,1470,613),X+Cap,Y+49*S,W-Cap*2,15*S);
}

float ARogueHUD::ObjectiveHeaderOffset(const ARogueGameMode* Game) const
{
    return 18.f+(Game&&Game->Phase==ERoguePhase::Playing&&!Game->GetWorldObjectiveText().IsEmpty()?MeasureLineHeight(13.f)+29.f:0.f);
}

void ARogueHUD::DrawWayfarerVitals(ARogueGameMode* Game)
{
    using namespace RogueWayfarerUI;
    const ARogueHero* Hero=Game->Hero; if(!Hero) return;
    constexpr float X=382.5f,Y=756.f,S=.45f;
    // Clip the imported illustrated fill to the measured inner frame contour.
    // The rounded ends extend beneath the metal rail, instead of ending at its centre.
    auto Well=[&](const FIntRect& Source,const FIntRect& Area,bool bRoundLeft,float Fraction,FLinearColor Tint)
    {
        if(Fraction<=0.f) return;
        UTexture2D* Texture=UIArt.FindRef(TEXT("WayfarerSymbols"));
        if(!Texture||!Texture->GetResource()) return;
        const FVector2D TopLeft(X+(Area.Min.X-18)*S,Y+(Area.Min.Y-42)*S);
        const FVector2D Size(Area.Width()*S,Area.Height()*S);
        FRogueCanvasClip Clip(Canvas,UIOrigin,UIScale,FBox2D(TopLeft,TopLeft+FVector2D(Size.X*FMath::Clamp(Fraction,0.f,1.f),Size.Y)));
        const float Radius=Area.Height()*.5f,CY=(Area.Min.Y+Area.Max.Y)*.5f;
        TArray<FVector2D> Points;
        if(bRoundLeft)
        {
            Points.Add(FVector2D(Area.Max.X,Area.Min.Y)); Points.Add(FVector2D(Area.Max.X,Area.Max.Y));
            for(int32 I=0;I<=20;++I) { const float A=PI*.5f+PI*I/20; Points.Add(FVector2D(Area.Min.X+Radius+FMath::Cos(A)*Radius,CY+FMath::Sin(A)*Radius)); }
        }
        else
        {
            Points.Add(FVector2D(Area.Min.X,Area.Max.Y)); Points.Add(FVector2D(Area.Min.X,Area.Min.Y));
            for(int32 I=0;I<=20;++I) { const float A=-PI*.5f+PI*I/20; Points.Add(FVector2D(Area.Max.X-Radius+FMath::Cos(A)*Radius,CY+FMath::Sin(A)*Radius)); }
        }
        const FVector2D Center((Area.Min.X+Area.Max.X)*.5f,CY);
        auto Position=[&](FVector2D P) { return UIOrigin+FVector2D(X+(P.X-18)*S,Y+(P.Y-42)*S)*UIScale; };
        auto UV=[&](FVector2D P) { return FVector2D((Source.Min.X+(P.X-Area.Min.X)/Area.Width()*Source.Width())/1536.,(Source.Min.Y+(P.Y-Area.Min.Y)/Area.Height()*Source.Height())/1024.); };
        TArray<FCanvasUVTri> Triangles;
        for(int32 I=0;I<Points.Num();++I)
        {
            FCanvasUVTri T;const FVector2D A=Points[I],B=Points[(I+1)%Points.Num()];
            T.V0_Pos=Position(Center);T.V1_Pos=Position(A);T.V2_Pos=Position(B);
            T.V0_UV=UV(Center);T.V1_UV=UV(A);T.V2_UV=UV(B);
            T.V0_Color=T.V1_Color=T.V2_Color=Tint;Triangles.Add(T);
        }
        FCanvasTriangleItem Item(Triangles,Texture->GetResource());Item.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Item);
    };
    const FIntRect HealthArea(94,150,638,208),DodgeArea(891,150,1446,208);
    Well(FIntRect(1072,487,1468,514),HealthArea,true,1.f,FLinearColor(.42f,.42f,.42f,1));
    const float Health=FMath::Clamp(Hero->Health/FMath::Max(1.f,Hero->Stats.MaxHealth),0.f,1.f);
    Well(FIntRect(1072,405,1468,432),HealthArea,true,Health,FLinearColor::White);
    const int32 Capacity=FMath::Max(1,Hero->GetMaxDodgeCharges()),Charges=Hero->GetDodgeCharges();
    Well(FIntRect(1072,651,1468,677),DodgeArea,false,1.f,FLinearColor(.42f,.42f,.42f,1));
    const float DodgeFill=(Charges+(Charges<Capacity?Hero->GetDodgeRechargeProgress():0.f))/Capacity;
    Well(FIntRect(1072,568,1468,596),DodgeArea,false,DodgeFill,FLinearColor::White);
    for(int32 I=1;I<Capacity;++I)
    {
        const float DividerX=X+(DodgeArea.Min.X+DodgeArea.Width()*float(I)/Capacity-18)*S;
        Rect(DividerX,Y+(DodgeArea.Min.Y-42)*S,.65f,DodgeArea.Height()*S,FLinearColor(.20f,.10f,.015f,.38f));
    }
    const FName Character=Profile()?Profile()->GetActiveCharacterId():FName(TEXT("FallenHoplite"));
    const int32 CharacterIndex=Character==TEXT("Hecate")?1:Character==TEXT("Atalanta")?2:Character==TEXT("StyxWolf")?3:0;
    // The portrait cutout stays transparent; its framed well has its own painted
    // scenery. Extend underneath the metal rim so no strip of floor leaks through.
    TalentBackdrop(CharacterIndex,X+(710-18)*S,Y+(98-42)*S,117*S,154*S);
    if(Character==TEXT("StyxWolf")&&UIArt.FindRef(TEXT("CombatPortraits")))
    {
        // Frame the wolf's head and shoulders, rather than the blade's full span.
        // This viewport crop leaves the original transparent illustration intact.
        ArtRegion(TEXT("CombatPortraits"),FVector2D(790./1254.,650./1254.),FVector2D(445./1254.,571./1254.),
            X+(712-18)*S,Y+(101-42)*S,113*S,145*S);
    }
    else CharacterPortrait(Character,X+(712-18)*S,Y+(101-42)*S,113*S,145*S);
    WayfarerRegion(FIntRect(18,42,1518,306),X,Y,1500*S,264*S);
    const FString HealthText=FString::Printf(TEXT("%.1f / %.1f"),FMath::Max(0.f,Hero->Health),Hero->Stats.MaxHealth);
    Label(HealthText,544,808,12,Ivory,210,true,27);
    const FString ChargeText=Charges==Capacity?FString::Printf(TEXT("%d / %d"),Charges,Capacity):
        FString::Printf(TEXT("%d / %d    %.1fs"),Charges,Capacity,Hero->GetDodgeRechargeRemaining());
    Label(ChargeText,895,808,12,Ivory,214,true,27);
    Label(FString::Printf(TEXT("%d"),Game->Level),720,870,13,Gold,52,true,22);
    const float XP=FMath::Clamp(float(Game->Experience)/FMath::Max(1,Game->ExperienceForNext),0.f,1.f);
    WayfarerProgressBar(100,885,1240,12,XP);
    Label(TEXT("[TAB] Build"),34,864,12,Muted,150,false,24);
    Label(Hero->IsManualAimEnabled()?TEXT("[B] Manual aim"):TEXT("[B] Auto aim"),1315,864,12,Muted,190,true,24);
    if(Game->Divinity&&Game->Divinity->GetRank(TEXT("RimeWard")))
    {
        const bool Ready=Game->Divinity->IsRimeWardReady();
        const int32 Index=URogueDivinity::FindPower(TEXT("RimeWard"));
        const auto& Catalog=URogueProgression::GetBoons();
        if(Catalog.IsValidIndex(Index)) DiamondPowerIcon(Catalog[Index].IconIndex,1090,798,34,Ready?FLinearColor::White:FLinearColor(.3f,.4f,.5f,.65f));
        Label(Ready?TEXT("WARD"):FString::Printf(TEXT("%.0fs"),Game->Divinity->GetRimeWardRechargeRemaining()),1107,835,10,Ready?FLinearColor(.48f,.81f,1.f,1):Muted,58,true,27);
    }
}

void ARogueHUD::DrawMinimap(ARogueGameMode* Game)
{
    using namespace RogueWayfarerUI;
    if(!Game->Hero||!Game->Expedition||!Canvas||!Canvas->Canvas) return;
    const FVector2D Center(1302,113);
    constexpr float Radius=72.f,WorldRadius=2100.f;
    // A circular translucent well has no rectangular corners and does not cover the center of the scene.
    TArray<FCanvasUVTri> Triangles;
    for(int32 I=0;I<48;++I)
    {
        const float A=2*PI*I/48,B=2*PI*(I+1)/48;
        FCanvasUVTri T;
        T.V0_Pos=UIOrigin+Center*UIScale;
        T.V1_Pos=UIOrigin+(Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius)*UIScale;
        T.V2_Pos=UIOrigin+(Center+FVector2D(FMath::Cos(B),FMath::Sin(B))*Radius)*UIScale;
        T.V0_Color=T.V1_Color=T.V2_Color=RogueSelectionStyle::PanelFill.CopyWithNewOpacity(.84f);Triangles.Add(T);
    }
    FCanvasTriangleItem Well(Triangles,GWhiteTexture);Well.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Well);
    TArray<FRogueMinimapMarker> Markers;
    Game->Expedition->QueryMinimap(Game->Hero->GetActorLocation(),WorldRadius,Markers,160);
    for(const FRogueMinimapMarker& Marker:Markers)
    {
        const FVector Delta=Marker.WorldPosition-Game->Hero->GetActorLocation();
        const FVector2D Offset=RogueMinimap::ProjectWorldVector(Delta);
        const FVector2D P=Center+Offset*(Radius/WorldRadius);
        if((P-Center).SizeSquared()>FMath::Square(Radius-9)) continue;
        if(Marker.Kind==ERogueMinimapKind::Experience)
        {
            const float Size=FMath::Clamp(1.5f+FMath::Loge(float(Marker.Count)+1.f)*.45f,2.f,4.f);
            Rect(P.X-Size*.5,P.Y-Size*.5,Size,Size,FLinearColor(.12f,.60f,.51f,.55f));continue;
        }
        int32 Symbol=Marker.Kind==ERogueMinimapKind::Heart?2:Marker.Kind==ERogueMinimapKind::Magnet?3:
            Marker.Kind==ERogueMinimapKind::OdynLightning?0:Marker.Kind==ERogueMinimapKind::Gear||Marker.Kind==ERogueMinimapKind::Treasure?5:1;
        const FIntRect& R=SymbolRects[Symbol];const float Height=Marker.Kind==ERogueMinimapKind::OdynLightning?17.f:13.f;
        const float Width=Height*R.Width()/R.Height();
        FLinearColor Tint=Marker.bConsumed?FLinearColor(.28f,.28f,.28f,.65f):!Marker.bAvailable?FLinearColor(.45f,.45f,.45f,.8f):FLinearColor::White;
        if(Marker.Kind==ERogueMinimapKind::Gear) Tint=URogueProgression::RarityColor(Marker.Rarity);
        WayfarerRegion(R,P.X-Width*.5f,P.Y-Height*.5f,Width,Height,Tint);
        if(Marker.bConsumed) Line(P.X-4,P.Y+4,P.X+4,P.Y-4,FLinearColor(.52f,.55f,.54f,.8f));
        else if(Marker.bActive) Border(P.X-8,P.Y-8,16,16,FLinearColor(.95f,.65f,.18f,.8f));
    }
    const FVector Direction=Game->Hero->GetAimDirection();
    FVector2D Forward=RogueMinimap::ProjectWorldVector(Direction);Forward.Normalize();if(Forward.IsNearlyZero()) Forward=FVector2D(0,-1);
    const FVector2D Side(-Forward.Y,Forward.X);
    FCanvasUVTri Arrow;
    Arrow.V0_Pos=UIOrigin+(Center+Forward*6)*UIScale;
    Arrow.V1_Pos=UIOrigin+(Center-Forward*4+Side*3.5)*UIScale;
    Arrow.V2_Pos=UIOrigin+(Center-Forward*4-Side*3.5)*UIScale;
    Arrow.V0_Color=Arrow.V1_Color=Arrow.V2_Color=FLinearColor(.56f,.95f,1.f,1);
    FCanvasTriangleItem PlayerArrow(Arrow,GWhiteTexture);PlayerArrow.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(PlayerArrow);
    WayfarerRegion(FIntRect(16,303,494,750),Center.X-98,Center.Y-92,196,184);
    // This is the current descent's collected currency, never the bank balance
    // or coins still lying on the ground. Its backing value resets at StartRun.
    ArtFrame(TEXT("Button"),24,6,1234,211,136,42,FLinearColor(.72f,.72f,.64f,1));
    ArtRegion(TEXT("RunObolCoin"),FVector2D(4./96.,5./48.),FVector2D(16./96.,16./48.),1242,216,32,32);
    const FString Coins=FString::FromInt(FMath::Max(0,Game->RunObols));
    float CoinSize=18.f;while(CoinSize>10.f&&(MeasureLabel(Coins,CoinSize)>80.f||MeasureLineHeight(CoinSize)>30.f))CoinSize-=.5f;
    Label(Coins,1318,232-MeasureLineHeight(CoinSize)*.5f,CoinSize,Ivory,80,true,30);
}

void ARogueHUD::DrawPlaying(ARogueGameMode* Game)
{
    using namespace RogueWayfarerUI;
    // Small floating labels cross bright marble as the camera moves. A tight
    // outline keeps them readable without adding an opaque HUD rectangle.
    const auto WorldLabel=[&](const FString& Text,float X,float Y,float Size,float Width,float Height)
    {
        const FLinearColor Outline(.003f,.004f,.006f,.95f);
        for(const FVector2D Offset:{FVector2D(-1,0),FVector2D(1,0),FVector2D(0,-1),FVector2D(0,1)})
            Label(Text,X+Offset.X,Y+Offset.Y,Size,Outline,Width,true,Height);
        Label(Text,X,Y,Size,Ivory,Width,true,Height);
    };
    if(Game->OdynLightningFlashRemaining>0&&Game->Phase==ERoguePhase::Playing)
    {
        const float Strength=Settings()?Settings()->CombatEffectsScale:1.f;
        DrawRect(FLinearColor(.85f,.93f,1.f,FMath::Clamp(Game->OdynLightningFlashRemaining*.22f,0.f,.11f)*Strength),0,0,Canvas->SizeX,Canvas->SizeY);
    }
    ObjectiveHUDRect=FBox2D(ForceInit);
    constexpr float TimerX=656.f,TimerY=8.f,TimerW=128.f,TimerH=54.f;
    const float ScaleX=TimerW/483.f,ScaleY=TimerH/117.f;
    const float WellLeft=TimerX+(574-526)*ScaleX,WellRight=TimerX+(961-526)*ScaleX;
    const float WellTop=TimerY+(515-487)*ScaleY,WellBottom=TimerY+(578-487)*ScaleY;
    const float RadiusX=31.5f*ScaleX,RadiusY=(WellBottom-WellTop)*.5f,CenterY=(WellTop+WellBottom)*.5f;
    TArray<FVector2D> TimerContour;
    for(int32 I=0;I<=16;++I)
    {
        const float A=-PI*.5f+PI*I/16.f;
        TimerContour.Add(FVector2D(WellRight-RadiusX+FMath::Cos(A)*RadiusX,CenterY+FMath::Sin(A)*RadiusY));
    }
    for(int32 I=0;I<=16;++I)
    {
        const float A=PI*.5f+PI*I/16.f;
        TimerContour.Add(FVector2D(WellLeft+RadiusX+FMath::Cos(A)*RadiusX,CenterY+FMath::Sin(A)*RadiusY));
    }
    WayfarerTexturedWell(nullptr,FIntRect(),TimerContour,RogueSelectionStyle::PanelFill);
    WayfarerTexturedWell(ChronicleMeters,FIntRect(930,224,1340,267),TimerContour,FLinearColor(.74f,.72f,.66f,1));
    WayfarerRegion(FIntRect(526,487,1009,604),TimerX,TimerY,TimerW,TimerH);
    const int32 Seconds=FMath::Max(0,FMath::FloorToInt(Game->RunTime));
    const FString Time=FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60);
    const float TextWidth=WellRight-WellLeft-8.f,TextHeight=WellBottom-WellTop-2.f;
    float TimeSize=20.f;while(TimeSize>12.f&&(MeasureLabel(Time,TimeSize)>TextWidth||MeasureLineHeight(TimeSize)>TextHeight))TimeSize-=.5f;
    Label(Time,720,CenterY-MeasureLineHeight(TimeSize)*.5f,TimeSize,Ivory,TextWidth,true,TextHeight);
    DrawWayfarerVitals(Game);DrawMinimap(Game);
    const float HeaderOffset=ObjectiveHeaderOffset(Game);
    if(IsValid(Game->Boss)&&Game->Boss->Health>0)
    {
        const bool Desert=Game->Boss->Kind==ARogueEnemy::TalosKind;
        const bool Causeway=Game->Boss->Kind==ARogueEnemy::AeacusKind;
        const FString BossTitle=Causeway?FString::Printf(TEXT("AEACUS, JUDGE OF THE DEAD  /  PHASE %d"),Game->Boss->GetCausewayPhase()):Desert?FString::Printf(TEXT("TALOS, THE LAST SENTINEL  /  PHASE %d"),Game->Boss->GetDunesPhase()):FString::Printf(TEXT("STYGIAN WARDEN  /  PHASE %d"),Game->Boss->GetWardenPhase());
        Label(BossTitle,720,58+HeaderOffset,12,Gold,480,true,26,true);
        Rect(530,87+HeaderOffset,380,5,FLinearColor(.05f,.01f,.02f,.8f));
        Rect(530,87+HeaderOffset,380*FMath::Clamp(Game->Boss->Health/FMath::Max(1.f,Game->Boss->MaxHealth),0.f,1.f),5,FLinearColor(.65f,.09f,.11f,1));
        const FString Attack=Causeway?Game->Boss->GetCausewayAttackName():Desert?(Game->Boss->IsDunesCoreExposed()?TEXT("OVERHEATED CORE / Attack now"):Game->Boss->GetDunesAttackName()):Game->Boss->TelegraphRemaining>0?Game->Boss->GetWardenAttackName():Game->Boss->GetWardenRecoveryRemaining()>0?TEXT("Recovering"):TEXT("");
        Label(Attack,720,98+HeaderOffset,11,Muted,390,true,24);
    }
    if(Game->Phase==ERoguePhase::Playing)
    {
        const bool MinibossPlate=Game->HasActiveMiniboss();
        const bool DuplicateArrival=MinibossPlate&&(Game->Announcement.StartsWith(TEXT("ASTERION, THE EXILED BULL"))||Game->Announcement.StartsWith(TEXT("THE SCORPION KING")));
        if(Game->AnnouncementRemaining>0&&!Game->Announcement.IsEmpty()&&!DuplicateArrival)
            WorldLabel(Game->Announcement,720,(MinibossPlate?130.f+32.f*ReadingScale:142.f)+HeaderOffset,15,700,64);
        const FString Objective=Game->GetWorldObjectiveText();
        if(!Objective.IsEmpty())
        {
            const float TitleHeight=MeasureLineHeight(13.f),BarY=74.f+TitleHeight+5.f;
            WorldLabel(Objective,720,74,13,510,TitleHeight+1.f);
            WayfarerProgressBar(490,BarY,460,16,Game->GetWorldObjectiveProgress());
            ObjectiveHUDRect=FBox2D(FVector2D(457,70),FVector2D(983,BarY+20));
        }
        const FString Blessing=Game->GetWorldBlessingText();
        if(!Blessing.IsEmpty()) Label(Blessing,720,727,12,FLinearColor(.36f,.69f,.59f,1),470,true,25);
    }
}
