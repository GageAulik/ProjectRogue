#include "RogueHUD.h"
#include "RogueNumberFormatting.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueBlessingLayout.h"
#include "RogueSelectionStyle.h"
#include "RogueDestinationLayout.h"
#include "RogueArtPreviewSubsystem.h"
#include "RoguePlayerController.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueDivinity.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueAudio.h"
#include "RogueSettings.h"
#include "RogueWorldInteraction.h"
#include "RogueScarcityVisualAudit.h"
#include "RogueCharacterDefinition.h"
#include "RogueAnimationProfile.h"
#include "RogueItemArt.h"
#include "RogueSpriteComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Misc/ScopeExit.h"
#include "SceneView.h"

namespace RogueUI
{
    const FLinearColor Ink(0,0,0,1);
    const FLinearColor Panel(0,0,0,1);
    const FLinearColor Raised(0,0,0,1);
    const FLinearColor Ivory=RogueSelectionStyle::Ivory;
    const FLinearColor Muted=RogueSelectionStyle::Muted;
    const FLinearColor Bronze=RogueSelectionStyle::Bronze;
    const FLinearColor Gold=RogueSelectionStyle::Gold;
    const FLinearColor Teal(.16f, .65f, .51f, 1.f);
    const FLinearColor Red(.79f, .23f, .23f, 1.f);
    const FLinearColor Rule(.37f,.25f,.12f,1);

    FString Clock(float Time)
    {
        const int32 Seconds = FMath::Max(0, FMath::FloorToInt(Time));
        return FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60);
    }

    FString StatNumber(float Value) { return FString::Printf(TEXT("%.0f"), Value); }


}

ARogueGameMode* ARogueHUD::Mode() const
{
    return GetWorld() ? GetWorld()->GetAuthGameMode<ARogueGameMode>() : nullptr;
}

URogueProgression* ARogueHUD::Profile() const
{
    if (const ARogueGameMode* Game = Mode(); Game && IsValid(Game->Progression)) return Game->Progression;
    UGameInstance* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    return Instance ? Instance->GetSubsystem<URogueProgression>() : nullptr;
}

URogueSettings* ARogueHUD::Settings() const
{
    UGameInstance* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    return Instance ? Instance->GetSubsystem<URogueSettings>() : nullptr;
}

const FHUDHitBox* ARogueHUD::GetHitBoxAtScreenCoordinates(FVector2D Position, bool bConsumingInput) const
{
    const FVector2D CanvasPosition = ScreenToCanvas(Position);
    // Preserve AHUD's priority order and consuming-input semantics while using
    // the same screen-to-canvas direction as its real click dispatch.
    for (const FHUDHitBox& Hit : HitBoxMap)
        if ((!bConsumingInput || Hit.ConsumesInput()) && Hit.Contains(CanvasPosition)) return &Hit;
    return nullptr;
}

void ARogueHUD::SetPreparationTab(int32 Tab)
{
    ClearKeywordInspection();
    const int32 NewTab = FMath::Clamp(Tab, 0, 9);
    if(NewTab==8){DealerCharacterView=nullptr;TooltipItemId.Invalidate();}
    if (PreparationTab != NewTab) FRogueAudio::Play(this, TEXT("Menu"));
    CancelGearDrag();
    ResetSalvageMode();
    if(NewTab==5 && PreparationTab!=5) ForgeTab=0;
    if(NewTab==0&&PreparationTab!=0)DestinationPreviewMap=NAME_None;
    if(NewTab==3&&PreparationTab!=3)ResetSettingsMenu();
    PreparationTab = NewTab;
    if(NewTab==4)ResetCharacterPreview();
    SanctuaryUpgradeStatus.Reset();
    if(NewTab==7&&Profile()&&UpgradeCharacterId.IsNone()) UpgradeCharacterId=Profile()->GetActiveCharacterId();
    if(NewTab==1||NewTab==5) RefreshEquipmentView();
    bTalentDragging = false;
    bTalentPanPending = false;
    ConfirmSalvage = INDEX_NONE;
    bConfirmRespec = false;
}

void ARogueHUD::Rect(float X, float Y, float W, float H, FLinearColor Color)
{
    DrawRect(Color, UIOrigin.X + X * UIScale, UIOrigin.Y + Y * UIScale, W * UIScale, H * UIScale);
}

void ARogueHUD::Line(float X1, float Y1, float X2, float Y2, FLinearColor Color, float Thickness)
{
    DrawLine(UIOrigin.X + X1 * UIScale, UIOrigin.Y + Y1 * UIScale,
             UIOrigin.X + X2 * UIScale, UIOrigin.Y + Y2 * UIScale, Color, Thickness * UIScale);
}

void ARogueHUD::Border(float X, float Y, float W, float H, FLinearColor Color, float Thickness)
{
    Line(X, Y, X + W, Y, Color, Thickness);
    Line(X + W, Y, X + W, Y + H, Color, Thickness);
    Line(X + W, Y + H, X, Y + H, Color, Thickness);
    Line(X, Y + H, X, Y, Color, Thickness);
}

void ARogueHUD::Button(FName Id, const FString& Value, float X, float Y, float W, float H, bool bEnabled, bool bPrimary)
{
    const bool bHover = bEnabled && Pointer.X >= X && Pointer.X <= X + W && Pointer.Y >= Y && Pointer.Y <= Y + H;
    ThemeFrame(ERogueUIFrameRole::Button,X,Y,W,H,bHover,bPrimary,bEnabled,RogueSelectionStyle::Bronze);
    // Keep live text inside the plain center, clear of the fixed end ornaments.
    const float HorizontalPadding=FMath::Max(FMath::Clamp(W*.075f,12.f,22.f),
        W>=H*1.4f&&H>=26.f?154.f*H/231.f+4.f:0.f);
    const float VerticalPadding=FMath::Clamp(H*.16f,5.f,8.f);
    const float InnerWidth=FMath::Max(12.f,W-HorizontalPadding*2.f);
    const float InnerHeight=FMath::Max(12.f,H-VerticalPadding*2.f);
    float TextSize=18.f;
    while(TextSize>10.f && (MeasureLabel(Value,TextSize,true)>InnerWidth || MeasureLineHeight(TextSize,true)>InnerHeight)) TextSize-=.5f;
    const float TextHeight=MeasureLineHeight(TextSize,true);
    // Stat-choice buttons in the forge are inspectable; navigation is not.
    const bool WasSuppressed=bKeywordCaptureSuppressed;
    bKeywordCaptureSuppressed=bDrawingKeywordInspector||(!Id.ToString().StartsWith(TEXT("Affix")));
    Label(Value,X+W*.5f,Y+(H-TextHeight)*.5f,TextSize,bEnabled?RogueUI::Ivory:RogueUI::Muted,InnerWidth,true,InnerHeight,true);
    bKeywordCaptureSuppressed=WasSuppressed;
    const bool bSalvageModalButton=Id==TEXT("ConfirmSalvageItem")||Id==TEXT("CancelSalvageItem");
    if (bEnabled)
    {
        AddHitBox(UIOrigin + FVector2D(X, Y) * UIScale, FVector2D(W, H) * UIScale, Id, true,bSalvageModalButton?210:bDrawingKeywordInspector?160:0);
        if (bLaunchSettings) LaunchSettingsRegions.Add(Id,FBox2D(FVector2D(X,Y),FVector2D(X+W,Y+H)));
    }
}

void ARogueHUD::Bar(float X, float Y, float W, float H, float Ratio, FLinearColor Color)
{
    Rect(X, Y, W, H, RogueUI::Ink);
    Rect(X + 2.f, Y + 2.f, (W - 4.f) * FMath::Clamp(Ratio, 0.f, 1.f), H - 4.f, Color);
    Border(X, Y, W, H, RogueUI::Rule);
}

void ARogueHUD::Panel(float X,float Y,float W,float H,bool bHighlight)
{
    ThemeFrame(ERogueUIFrameRole::Panel,X,Y,W,H,false,bHighlight,true,RogueSelectionStyle::Bronze);
}

void ARogueHUD::DrawCornerOrnament(float X,float Y,float W,float H)
{
    // The imported panel owns all carved borders and corners.
}

void ARogueHUD::Meander(float X,float Y,float W,FLinearColor Color)
{
    const float OrnamentWidth=FMath::Min(76.f,W*.5f),EdgeWidth=(W-OrnamentWidth)*.5f;
    ArtRegion(TEXT("Button"),FVector2D(.26f,.184f),FVector2D(.28f,.004f),X,Y+6,EdgeWidth,1.5f,Color);
    Ornament(1,X+EdgeWidth,Y-9,OrnamentWidth,30,FLinearColor::White);
    ArtRegion(TEXT("Button"),FVector2D(.26f,.184f),FVector2D(.28f,.004f),X+EdgeWidth+OrnamentWidth,Y+6,EdgeWidth,1.5f,Color);
}
void ARogueHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GEngine || Canvas->SizeX <= 0 || Canvas->SizeY <= 0) return;
    CanvasScreenOrigin = Canvas->SceneView ? FVector2D(Canvas->SceneView->UnscaledViewRect.Min) : FVector2D::ZeroVector;
    LoadFonts();
    TextOverflowCount = 0;
    UIScale = FMath::Min(Canvas->SizeX / 1440.f, Canvas->SizeY / 900.f);
    TextDPI = Canvas->Canvas ? Canvas->Canvas->GetDPIScale() : 1.f;
    ReadingScale = Settings() ? Settings()->InterfaceScale : 1.f;
    LoadUIArt();
    if (!bTriedIconAtlas)
    {
        bTriedIconAtlas = true;
        IconAtlas = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Art/T_RogueExpansion.T_RogueExpansion"));
        RelicIconAtlas = LoadObject<UTexture2D>(nullptr, RogueItemArt::TexturePath());
        for(FName Name:{FName(TEXT("Earthsplitter")),FName(TEXT("PackwardensBond"))})
        {
            const FString Path=FString::Printf(TEXT("/Game/Art/Ascendant/T_%s.T_%s"),*Name.ToString(),*Name.ToString());
            if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path))UIArt.Add(Name,Texture);
        }
    }
    UIOrigin = FVector2D((Canvas->SizeX - 1440.f * UIScale) * .5f, (Canvas->SizeY - 900.f * UIScale) * .5f);
    float MouseX = -1000.f, MouseY = -1000.f;
    if (CursorAuditState > 0) Pointer = (ScreenToCanvas(CursorAuditPosition) - UIOrigin) / UIScale;
    else if (PlayerOwner && PlayerOwner->GetMousePosition(MouseX, MouseY)) Pointer = (ScreenToCanvas(FVector2D(MouseX, MouseY)) - UIOrigin) / UIScale;
    else Pointer = FVector2D(-1000.f, -1000.f);
    ON_SCOPE_EXIT
    {
        const ERogueLaunchPhase LaunchPhase = GetLaunchPhase();
        if (LaunchPhase==ERogueLaunchPhase::MainMenu || LaunchPhase==ERogueLaunchPhase::AwaitingConsent || LaunchPhase==ERogueLaunchPhase::Complete)
            DrawCustomCursor();
    };
    LaunchSettingsRegions.Reset();
    if (DrawLaunchScreen())
    {
        DrawLaunchSettingsFocus();
        return;
    }
    if (IsStartupTelemetryPromptOpen())
    {
        DrawStartupTelemetryPrompt();
        return;
    }
    HandleSettingsDrag();
    BeginKeywordFrame();
    ON_SCOPE_EXIT {EndKeywordFrame();DrawKeywordInspector();DrawSalvageOverlay();};

    ARogueGameMode* Game = Mode();
    if (!Game) return;
    if(auto* Audit=GetWorld()->GetSubsystem<URogueScarcityVisualAudit>();Audit&&Audit->WantsArtComparison())
    {DrawScarcityArtAudit();return;}
    if(!Game->bRunOverviewOpen||RunOverviewTab!=0)
    {BuildHoverId=NAME_None;BuildTooltipBounds=FBox2D(ForceInit);BuildTooltipScroll=0.f;BuildTooltipText.Reset();BuildHoverRegions.Reset();}
    if(Game->Phase!=ERoguePhase::ChoosingBoon||Game->bRunOverviewOpen) ArmedGiftAction=NAME_None;
    if(auto* Preview=GetWorld()->GetSubsystem<URogueArtPreviewSubsystem>())
    {
        Preview->DrawHUD(this);DrawOverheadHealthBars(Game);DrawWardenWarnings(Game);return;
    }
    DrawOverheadHealthBars(Game);
    DrawWardenWarnings(Game);
    if(auto* CombatText=GetWorld()->GetSubsystem<URogueCombatTextSubsystem>())CombatText->Draw(Canvas,PlayerOwner);
    GearRegions.Reset(); MenuTheme=INDEX_NONE;
    if (Game->Phase == ERoguePhase::Preparation)
    {
        if (Game->bInSanctuary && !Game->bSanctuaryMenuOpen) DrawSanctuary(Game);
        else DrawPreparation(Game, Profile());
    }
    else
    {
        if(Game->Phase==ERoguePhase::Playing||Game->Phase==ERoguePhase::Paused)DrawGroundItemLabels();
        DrawPlaying(Game);
        if(Game->Phase==ERoguePhase::Playing&&!Game->bRunOverviewOpen)DrawPowerScrollMarkers(Game);
        if(Game->bRunOverviewOpen) { DrawRunOverview(Game,Profile()); DrawGearOverlay(); DrawEvolutionNotice(Game); return; }
        if (Game->Phase == ERoguePhase::ChoosingBoon) DrawBoons(Game);
        else if (Game->Phase == ERoguePhase::Interacting) DrawWorldInteraction(Game);
        else if (Game->Phase == ERoguePhase::Paused) { if (bPauseSettings) DrawSettings(true); else DrawPause(); }
        else if (Game->Phase == ERoguePhase::Victory || Game->Phase == ERoguePhase::Defeat) DrawResults(Game);
    }
    DrawNearbyInteractionPrompt(Game);
    DrawGearOverlay();
    DrawEvolutionNotice(Game);
    DrawLaunchLobbyFade();
    DrawDescentPoolFade(Game);
}

void ARogueHUD::DrawPreparation(ARogueGameMode* Game, URogueProgression* Progression)
{
    if(PreparationTab==3){DrawSettings();return;}
    if (PreparationTab==2 && Progression) { DrawTalents(Progression); return; }
    if (PreparationTab==0 && Progression) { DrawEmbark(Game,Progression); return; }
    if (PreparationTab==4 && Progression) { DrawCharacters(Progression); return; }
    DrawRect(FLinearColor(0,0,0,.72f),0,0,Canvas->SizeX,Canvas->SizeY);
    const int32 Themes[]={3,1,4,4,4,1,0,2,7,5};
    DrawMenuBackdrop(Themes[FMath::Clamp(PreparationTab,0,9)]);
    // The heading owns its ornament; a second frame behind it only crowds the
    // navigation row and duplicates the banner's rails.
    Line(102,174,1336,174,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.42f),1.f);

    const bool bUpgradeMenu=PreparationTab>=6;
    const TCHAR* Titles[]={TEXT("DESTINATIONS"),TEXT("EQUIPMENT"),TEXT("TALENTS"),TEXT("SETTINGS"),TEXT("CAMPFIRE"),TEXT("FORGE"),TEXT("DIFFICULTY"),TEXT("BLESSING UPGRADES"),TEXT("SHADY DEALER"),TEXT("ACHIEVEMENTS")};
    MenuHeading(Titles[FMath::Clamp(PreparationTab,0,9)],FString(),720,20,590);
    Label(TEXT("OBOLS"),1232,53,11,RogueUI::Gold,108,true,27);
    Label(Progression?FString::FromInt(Progression->Obols):TEXT("--"),1232,80,26,RogueUI::Ivory,150,true,37);
    struct FTab { const TCHAR* Name; int32 Id; float Width; };
    const FTab Tabs[]={{TEXT("Embark"),0,130},{TEXT("Equipment"),1,146},{TEXT("Talents"),2,132},{TEXT("Characters"),4,150},{TEXT("Forge"),5,120},{TEXT("Settings"),3,130}};
    float X=102;
    if(bUpgradeMenu) Button(TEXT("Tab0"),TEXT("Embark"),102,124,170,36);
    else for (const FTab& Tab:Tabs) { Button(FName(*FString::Printf(TEXT("Tab%d"),Tab.Id)),Tab.Name,X,124,Tab.Width,36,true,PreparationTab==Tab.Id); X+=Tab.Width+10; }
    Button(TEXT("CloseSanctuary"),TEXT("CLOSE  [TAB]"),1108,124,228,36);
    if (!Progression) { Label(TEXT("Preparing your chronicle..."),720,430,28,RogueUI::Ivory,1000,true); return; }
    if (PreparationTab==0) DrawEmbark(Game,Progression);
    else if (PreparationTab==1) DrawInventory(Progression);
    else if (PreparationTab==2) DrawTalents(Progression);
    else if (PreparationTab==3) DrawSettings();
    else if (PreparationTab==4) DrawCharacters(Progression);
    else if (PreparationTab==5) DrawForge(Progression);
    else if (PreparationTab==6) DrawSanctuaryDifficulty(Progression);
    else if(PreparationTab==7) DrawSanctuaryBlessingUpgrades(Progression);
    else if(PreparationTab==8) DrawSanctuaryDealer(Progression);
    else if(PreparationTab==9) DrawQuestJournal(Progression);
    const bool bPending=Progression->HasAnyPendingReroll();
    if (bPending && (PreparationTab!=5 || !EquipmentView() || !EquipmentView()->HasPendingReroll()))
        Button(TEXT("ResumeForge"),TEXT("A FORGE CHOICE IS WAITING  —  REVIEW OLD / NEW ROLL"),312,840,816,34,true,true);
    else if(Progression->LastSaveSucceeded&&PreparationTab==9)
        Label(TEXT("Arrows / D-pad: Focus     Enter / A: Select     Q,E / LB,RB: Category     Esc / B: Back"),720,851,11,RogueUI::Muted,1210,true,25);
    else if(Progression->LastSaveSucceeded&&(PreparationTab==1||PreparationTab==2||PreparationTab==5||bUpgradeMenu))
        Label(TEXT("ALT  Inspect"),1245,851,10,RogueUI::Muted,130,false,24);
    else if(!Progression->LastSaveSucceeded)Label(TEXT("Progress is held this session; the latest disk save failed."),720,851,12,RogueUI::Gold,1210,true,25);
}
void ARogueHUD::Icon(FName Name, float X, float Y, float Size, FLinearColor Tint)
{
    const int32 ScarcityCell=RogueScarcityItems::ArtIndex(Name);
    if(ScarcityCell!=INDEX_NONE)
    {
        // Never briefly render the finely detailed source while the coarse shader loads.
        SampledMasteryIcon(16+ScarcityCell,X+3,Y+3,Size-6,Tint);
        return;
    }
    const int32 HelmCell=RogueItemArt::HelmIndex(Name);
    if(HelmCell!=INDEX_NONE&&SampledMasteryIcon(12+HelmCell,X+3,Y+3,Size-6,Tint))return;
    FVector2D RelicUV, RelicSize;
    UTexture2D* ItemTexture=RogueItemArt::HelmIndex(Name)!=INDEX_NONE?UIArt.FindRef(TEXT("HelmIcons")).Get():(Name==TEXT("Earthsplitter")||Name==TEXT("PackwardensBond"))?UIArt.FindRef(Name).Get():RogueItemArt::WolfRelicIndex(Name)!=INDEX_NONE?UIArt.FindRef(TEXT("WolfRelics")).Get():RogueEquipmentArt::ExpansionIndex(Name)!=INDEX_NONE?UIArt.FindRef(TEXT("EquipmentExpansion")).Get():RogueItemArt::IsVariant(Name)?UIArt.FindRef(TEXT("EquipmentVariants")).Get():RelicIconAtlas.Get();
    if (ItemTexture && RogueItemArt::GetUV(Name,RelicUV,RelicSize))
    {
        const FVector2D Inset(.5/ItemTexture->GetSizeX(),.5/ItemTexture->GetSizeY()); RelicUV+=Inset; RelicSize-=Inset*2;
        DrawTexture(ItemTexture,UIOrigin.X+(X+3)*UIScale,UIOrigin.Y+(Y+3)*UIScale,(Size-6)*UIScale,(Size-6)*UIScale,
            RelicUV.X,RelicUV.Y,RelicSize.X,RelicSize.Y,Tint,BLEND_Translucent);
        return;
    }
    FVector2D UVMin,UVMax;
    if(!IconAtlas || !URogueSpriteComponent::GetAtlasUV(Name,UVMin,UVMax)) return;
    const FVector2D UVSize=UVMax-UVMin;
    const float PixelW=IconAtlas->GetSizeX()*UVSize.X,PixelH=IconAtlas->GetSizeY()*UVSize.Y;
    if(PixelW<=0||PixelH<=0) return;
    const float Fit=(Size-6.f)/FMath::Max(PixelW,PixelH),W=PixelW*Fit,H=PixelH*Fit;
    DrawTexture(IconAtlas,UIOrigin.X+(X+(Size-W)*.5f)*UIScale,UIOrigin.Y+(Y+(Size-H)*.5f)*UIScale,
        W*UIScale,H*UIScale,UVMin.X,UVMin.Y,UVSize.X,UVSize.Y,Tint,BLEND_Translucent);
}
void ARogueHUD::Portrait(FName ProfileId, float X, float Y, float W, float H)
{
    if (ProfileId==TEXT("Hoplite")) ProfileId=TEXT("HopliteSpear");
    URogueAnimationProfile* Animation=PortraitProfiles.FindRef(ProfileId);
    if (!Animation)
    {
        Animation=URogueAnimationProfile::Resolve(ProfileId);
        if (Animation) PortraitProfiles.Add(ProfileId,Animation);
    }
    if (!Animation) return;
    UTexture2D* Texture=Animation->Texture.LoadSynchronous();
    const FRogueAnimationClip* Clip=Animation->FindClip(ERogueAnimationState::Idle);
    if (!Texture || !Clip) return;
    const FRogueAnimationFrame Frame=Animation->GetFrameLayout(Clip->FirstFrame);
    const FVector2D UVSize=Frame.UVMax-Frame.UVMin;
    const float CellW=Texture->GetSizeX()*UVSize.X;
    const float CellH=Texture->GetSizeY()*UVSize.Y;
    if(CellW<=0 || CellH<=0) return;
    const float Fit=FMath::Min(W/CellW,H/CellH);
    DrawTexture(Texture,UIOrigin.X+(X+(W-CellW*Fit)*.5f)*UIScale,UIOrigin.Y+(Y+(H-CellH*Fit)*.5f)*UIScale,
        CellW*Fit*UIScale,CellH*Fit*UIScale,Frame.UVMin.X,Frame.UVMin.Y,UVSize.X,UVSize.Y,FLinearColor::White,BLEND_Translucent);
}
void ARogueHUD::DrawSanctuary(ARogueGameMode* Game)
{
    if (URogueProgression* Progression=Profile(); Progression && Progression->HasAnyPendingReroll())
    {
        ArtFrame(TEXT("Button"),24,10,490,708,460,40);
        Label(TEXT("FORGE CHOICE WAITING  /  I TO REVIEW"),720,718,15,RogueUI::Gold,434,true,27);
    }
}

void ARogueHUD::DrawBoons(ARogueGameMode* Game)
{
    // Retain the original card paintings and their complete black backing.
    DrawRect(FLinearColor::Black,0,0,Canvas->SizeX,Canvas->SizeY);
    const bool bScroll=Game->ActivePowerScrollId!=0;
    SelectionChoiceHeader(bScroll?TEXT("Choose a Power"):TEXT("Choose an Upgrade"));

    const auto& Definitions=URogueProgression::GetBoons();
    const int32 Count=FMath::Min(3,Game->BoonChoices.Num());
    if(PresentedGiftChoices!=Game->BoonChoices) GiftFocus=FMath::Clamp(GiftFocus,0,FMath::Max(0,Count-1));
    PresentedGiftChoices=Game->BoonChoices; PresentedGiftRarities=Game->BoonChoiceRarities;
    GiftHover=INDEX_NONE;
    if(!Pointer.Equals(GiftLastPointer,.5f)) bGiftKeyboardFocus=false;
    GiftLastPointer=Pointer;
    for(int32 Choice=0;Choice<Count;++Choice)
        if(RogueBlessingLayout::CardBounds(Choice,Count).IsInsideOrOn(Pointer)) GiftHover=Choice;

    // The same acquisition category is shown by choices and owned build details.
    const FLinearColor BodyColor=RogueSelectionStyle::Ivory,QuietColor=RogueSelectionStyle::Muted,NextColor=RogueSelectionStyle::Success;

    for(int32 Choice=0;Choice<Count;++Choice)
    {
        const int32 Index=Game->BoonChoices[Choice]; if(!Definitions.IsValidIndex(Index)) continue;
        const auto& Boon=Definitions[Index];
        const FBox2D Card=RogueBlessingLayout::CardBounds(Choice,Count);
        const float X=Card.Min.X;
        const FString CategoryLabel=FString::Printf(TEXT("%s  /  %s"),*URogueDivinity::GetCategoryName(Boon.Id),*Boon.Deity);
        BeginKeywordSource(FName(*FString::Printf(TEXT("Gift%d"),Choice)),Boon.Name,Card,
            CategoryLabel+TEXT("\n\n")+(Game->Divinity?Game->Divinity->DescribeChoice(Choice):Boon.Description));
        const ERogueRarity Rarity=Game->BoonChoiceRarities.IsValidIndex(Choice)?Game->BoonChoiceRarities[Choice]:ERogueRarity::Common;
        const FLinearColor Quality=Rarity==ERogueRarity::Common?RogueUI::Ivory:URogueProgression::RarityColor(Rarity);
        const bool bFocused=bGiftKeyboardFocus?GiftFocus==Choice:GiftHover==Choice;
        ThemeFrame(ERogueUIFrameRole::ProtectedPowerCard,Card.Min.X,Card.Min.Y,Card.GetSize().X,Card.GetSize().Y,GiftHover==Choice,bFocused,true,Quality);
        SelectionPowerIcon(Boon.IconIndex,X+153,188,98,GiftHover==Choice,bFocused,Quality);
        Label(Boon.Name,X+202,326,23,Quality,288,true,54,true);
        const int32 CurrentRank=Game->BoonRank(Index);
        const int32 NextRank=Game->Divinity?Game->Divinity->GetNextRank(Index):CurrentRank;
        const FString RankText=!Boon.bRepeatable&&CurrentRank>=Boon.MaxRank?FString::Printf(TEXT("Rank %d  /  Max rank"),CurrentRank):
            CurrentRank>0?FString::Printf(TEXT("Rank %d  →  %d"),CurrentRank,NextRank):FString::Printf(TEXT("Rank %d"),NextRank);
        Label(RankText,X+202,384,13,BodyColor,288,true,25);
        Label(URogueProgression::RarityName(Rarity),X+202,414,16,Quality,288,true,28);
        Label(CategoryLabel,X+202,450,14,QuietColor,288,true,28);
        Rect(X+58,491,288,1,RogueSelectionStyle::Bronze.CopyWithNewOpacity(.5f));

        // Keep all authoritative descriptions and current/next values. Measure
        // the three paragraphs together so one body size fits the writing area.
        const FString Description=Game->Divinity?Game->Divinity->DescribeChoice(Choice):Boon.Description;
        TArray<FString> Paragraphs;
        Description.ParseIntoArray(Paragraphs,TEXT("\n\n"),true);
        auto WrappedLines=[&](const FString& Paragraph,float Size)
        {
            TArray<FString> HardLines; Paragraph.ParseIntoArray(HardLines,TEXT("\n"),false);
            int32 Lines=0;
            for(const FString& HardLine:HardLines)
            {
                if(MeasureLabel(HardLine,Size)<=286.f) { ++Lines; continue; }
                TArray<FString> Words; HardLine.ParseIntoArrayWS(Words); FString Current;
                for(const FString& Word:Words)
                {
                    const FString Trial=Current.IsEmpty()?Word:Current+TEXT(" ")+Word;
                    if(!Current.IsEmpty()&&MeasureLabel(Trial,Size)>286.f) { ++Lines; Current.Reset(); }
                    if(MeasureLabel(Word,Size)>286.f)
                    {
                        for(TCHAR Character:Word)
                        {
                            const FString Next=Current+FString::Chr(Character);
                            if(!Current.IsEmpty()&&MeasureLabel(Next,Size)>286.f) { ++Lines; Current.Reset(); }
                            Current.AppendChar(Character);
                        }
                    }
                    else Current+=(Current.IsEmpty()?TEXT(""):TEXT(" "))+Word;
                }
                ++Lines;
            }
            return FMath::Max(1,Lines);
        };
        float BodySize=17.f;
        auto RequiredHeight=[&](float Size)
        {
            int32 Lines=0; for(const FString& Paragraph:Paragraphs) Lines+=WrappedLines(Paragraph,Size);
            return Lines*MeasureLineHeight(Size)+FMath::Max(0,Paragraphs.Num()-1)*10.f;
        };
        while(BodySize>10.f&&RequiredHeight(BodySize)>267.f) BodySize-=.5f;
        const float LineHeight=MeasureLineHeight(BodySize);
        float CursorY=508.f;
        for(int32 Paragraph=0;Paragraph<Paragraphs.Num();++Paragraph)
        {
            const float Remaining=775.f-CursorY;
            if(Remaining<=0.f) break;
            const float Height=WrappedLines(Paragraphs[Paragraph],BodySize)*LineHeight;
            const FLinearColor Color=Paragraph==0?BodyColor:Paragraphs[Paragraph].StartsWith(TEXT("Next:"))?NextColor:QuietColor;
            CursorY+=Label(Paragraphs[Paragraph],X+58,CursorY,BodySize,Color,288,false,FMath::Min(Height+.5f,Remaining));
            CursorY+=10.f;
        }
        Label(FString::Printf(TEXT("[%d]"),Choice+1),X+202,790,13,bFocused?FLinearColor(1.f,.59f,.20f,1):QuietColor,90,true,23);
        if(Game->Divinity&&Game->Divinity->IsChoiceLocked(Choice))
        {
            const FLinearColor LockColor(.40f,.79f,.48f,1);
            BlessingActionIcon(TEXT("BlessingLock"),X+147,823,15,LockColor);
            Label(TEXT("LOCKED"),X+213,819,12,LockColor,94,true,24);
        }
        AddHitBox(UIOrigin+Card.Min*UIScale,Card.GetSize()*UIScale,FName(*FString::Printf(TEXT("Boon%d"),Choice)),true,10);
        EndKeywordSource();
    }
    DrawBlessingActions(Game);
    Label(bScroll?TEXT("[1 / 2 / 3] Choose  /  [ESC] Leave scroll  /  Hold ALT to inspect  /  [TAB] Your build"):
        TEXT("Click or [1 / 2 / 3] choose  /  Hold ALT to inspect underlined terms  /  [TAB] your build"),640,877,11,QuietColor,1160,true,27);
}

bool ARogueHUD::ChooseGift(int32 Choice)
{
    if(IsKeywordInputBlocked())return false;
    ARogueGameMode* Game=Mode();
    if(!Game||Game->Phase!=ERoguePhase::ChoosingBoon||Game->bRunOverviewOpen||!Game->BoonChoices.IsValidIndex(Choice)
        ||LastGiftAcceptedFrame==GFrameCounter||PresentedGiftChoices!=Game->BoonChoices||PresentedGiftRarities!=Game->BoonChoiceRarities) return false;
    // A queued level may replace the choices immediately. Invalidate the displayed
    // offer before accepting so one input cannot spill into that unseen next offer.
    PresentedGiftChoices.Reset(); PresentedGiftRarities.Reset(); LastGiftAcceptedFrame=GFrameCounter;
    GiftFocus=Choice; Game->ChooseBoon(Choice); FRogueAudio::Play(this,TEXT("Menu")); return true;
}

void ARogueHUD::HandleGiftInput()
{
    if(IsKeywordInputBlocked())return;
    ARogueGameMode* Game=Mode(); if(!Game||!PlayerOwner||Game->bRunOverviewOpen||Game->BoonChoices.IsEmpty()) return;
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Escape)) { ArmedGiftAction=NAME_None;GiftActionStatus.Reset();return; }
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::R)) { HandleBlessingAction(TEXT("BlessingReroll"));return; }
    int32 Choice=INDEX_NONE;
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Left)) { GiftFocus=(GiftFocus+Game->BoonChoices.Num()-1)%Game->BoonChoices.Num(); bGiftKeyboardFocus=true; }
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Right)) { GiftFocus=(GiftFocus+1)%Game->BoonChoices.Num(); bGiftKeyboardFocus=true; }
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::One)||PlayerOwner->WasInputKeyJustPressed(EKeys::NumPadOne)) Choice=0;
    else if(PlayerOwner->WasInputKeyJustPressed(EKeys::Two)||PlayerOwner->WasInputKeyJustPressed(EKeys::NumPadTwo)) Choice=1;
    else if(PlayerOwner->WasInputKeyJustPressed(EKeys::Three)||PlayerOwner->WasInputKeyJustPressed(EKeys::NumPadThree)) Choice=2;
    else if(PlayerOwner->WasInputKeyJustPressed(EKeys::Enter)) Choice=!bGiftKeyboardFocus&&GiftHover!=INDEX_NONE?GiftHover:GiftFocus;
    if(Choice!=INDEX_NONE) HandleBlessingCard(Choice);
}

void ARogueHUD::DrawPause()
{
    DrawRect(FLinearColor(0,0,0,.88f),0,0,Canvas->SizeX,Canvas->SizeY);
    DrawMenuBackdrop(3);
    Panel(242,126,956,664);MenuHeading(TEXT("PAUSED"),TEXT("The descent waits"),720,111,650);
    const URogueCharacterDefinition* Character=Profile()?Profile()->GetCharacterDefinition():nullptr;
    CharacterPortrait(Character?Character->CharacterId:TEXT("FallenHoplite"),305,304,224,294);
    if(Character)Label(Character->DisplayName.ToString(),417,625,23,RogueUI::Gold,240,true,42,true);
    Line(552,292,552,694,RogueUI::Bronze);
    Button(TEXT("Resume"),TEXT("RESUME  [ESC / ENTER]"),601,307,514,59,true,true);
    Button(TEXT("InspectRun"),TEXT("YOUR BUILD  [TAB]"),601,389,514,51);
    Button(TEXT("PauseSettings"),TEXT("SETTINGS"),601,464,514,51);
    Button(TEXT("EndDescent"),TEXT("END DESCENT"),601,622,514,51);
    Label(TEXT("Keep earned rewards and return to the Sanctuary."),858,684,12,RogueUI::Muted,490,true,43);
}

void ARogueHUD::DrawDescentPoolFade(ARogueGameMode* Game)
{
    if(!Canvas||!Game)return;
    const float Alpha=Game->GetDescentPoolFadeOpacity();
    if(Alpha>0.f)DrawRect(FLinearColor(0,0,0,Alpha),0,0,Canvas->SizeX,Canvas->SizeY);
}
void ARogueHUD::NotifyHitBoxClick(FName BoxName)
{
    // Native hit-box notifications come from the pointer. Keyboard activation
    // calls HandleSettingClick directly, so it cannot be confused with a click
    // after navigating while the pointer stayed still.
    if(IsSettingsMenuOpen()&&SettingsRegions.Contains(BoxName))
    {
        bSettingsKeyboardFocus=false;
        const int32 Index=SettingsActions.IndexOfByKey(BoxName);
        if(Index!=INDEX_NONE)SettingsFocus=Index;
    }
    if(PlayerOwner&&PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton)&&RogueSelectionStyle::IsActionableHit(BoxName))
        FRogueAudio::Play(this,TEXT("UIClick"));
    if (HandleStartupTelemetryClick(BoxName)) return;
    if (HandleLaunchClick(BoxName)) return;
    if(bSalvageClickDrain) return;
    if(ConfirmSalvageItemId.IsValid()) { HandleSalvageClick(BoxName.ToString()); return; }
    if(HandleKeywordClick(BoxName))return;
    Super::NotifyHitBoxClick(BoxName);
    ARogueGameMode* Game = Mode();
    if (!Game) return;
    const FString Id = BoxName.ToString();
    if(Game->Phase==ERoguePhase::Victory || Game->Phase==ERoguePhase::Defeat)
    {
        HandleResultsClick(Id);
        return;
    }
    if(Game->bRunOverviewOpen)
    {
        if(Game->Divinity&&Game->Divinity->IsEvolutionChoiceRequired())bEvolutionSelectionOpen=true;
        if(Id==TEXT("OpenEvolution"))
        {bEvolutionSelectionOpen=true;SelectedEvolutionParent=NAME_None;ClearRunOverviewFocus();return;}
        if(bEvolutionSelectionOpen)
        {
            if(Id==TEXT("EvolutionBack"))NavigateRunOverviewBack();
            else if(Id.StartsWith(TEXT("EvolutionParent."))&&Game->Divinity)
            {const FName Parent(*Id.RightChop(16));if(Game->Divinity->IsEvolutionEligible(Parent)){SelectedEvolutionParent=Parent;EvolutionFocus=0;}}
            else if(Id.StartsWith(TEXT("EvolutionSelect."))&&Game->Divinity)
            {if(Game->Divinity->TryAscend(FName(*Id.RightChop(16)))){bEvolutionSelectionOpen=false;SelectedEvolutionParent=NAME_None;}}
            return;
        }
        if(Id==TEXT("CloseOverview")) Game->ToggleRunOverview();
        else if(Id==TEXT("OverviewBack")) NavigateRunOverviewBack();
        else if(Id.StartsWith(TEXT("OverviewTab"))) SetRunOverviewTab(FCString::Atoi(*Id.Mid(11)));
        else if(RunOverviewTab==0&&Id.StartsWith(TEXT("OverviewSchool"))) { OverviewSchool=FCString::Atoi(*Id.Mid(14)); OverviewPowerPage=0; }
        else if(RunOverviewTab==0&&Id==TEXT("OverviewPrev")) OverviewPowerPage=FMath::Max(0,OverviewPowerPage-1);
        else if(RunOverviewTab==0&&Id==TEXT("OverviewNext")) ++OverviewPowerPage;
        else if(RunOverviewTab==1) HandleGearClick(Id);
        else if(RunOverviewTab==2) HandleTalentClick(Id,Profile(),true);
        return;
    }

    if(Game->Phase==ERoguePhase::Preparation && Id==TEXT("ResumeForge"))
    {
        if(URogueProgression* Account=Profile())
            for(const auto* Character:Account->GetAvailableCharacters())
                if(URogueProgression* View=Account->CreateCharacterView(Character->CharacterId); View&&View->HasPendingReroll())
                { InspectedCharacterId=Character->CharacterId; RefreshEquipmentView(); break; }
        Game->OpenSanctuaryMenu(5); SetForgeTab(0); return;
    }
    if (Game->Phase == ERoguePhase::Interacting)
    {
        if (Id == TEXT("CancelWorldChoice")) { Game->CancelWorldInteraction(); FRogueAudio::Play(this, TEXT("Menu")); }
        else if (Id.StartsWith(TEXT("WorldChoice")))
        {
            const int32 ChoiceId = FCString::Atoi(*Id.Mid(11));
            const TArray<FRogueWorldChoice> Choices = Game->GetRunInteractionChoices();
            const FRogueWorldChoice* Choice = Choices.FindByPredicate([ChoiceId](const FRogueWorldChoice& Value) { return Value.ChoiceId == ChoiceId; });
            if (Choice && Choice->bAvailable && !IsKeywordInputBlocked() && LastWorldChoiceAcceptedFrame!=GFrameCounter)
            { LastWorldChoiceAcceptedFrame=GFrameCounter;Game->ChooseWorldInteraction(ChoiceId);FRogueAudio::Play(this,TEXT("Menu")); }
        }
        return;
    }
    const bool bSettingsVisible = (Game->Phase == ERoguePhase::Preparation && Game->bSanctuaryMenuOpen && PreparationTab == 3)
        || (Game->Phase == ERoguePhase::Paused && bPauseSettings);
    if (bSettingsVisible)
    {
        HandleSettingClick(BoxName);
        return;
    }
    if (Game->Phase == ERoguePhase::Preparation && Game->bSanctuaryMenuOpen)
    {
        URogueProgression* Progression = Profile();
        if (Id == TEXT("CloseSanctuary")) { ResetSalvageMode(); Game->CloseSanctuaryMenu(); ConfirmSalvage = INDEX_NONE; bConfirmRespec = false; }
        else if (Id.StartsWith(TEXT("Tab"))) SetPreparationTab(FCString::Atoi(*Id.Mid(3)));
        else if (PreparationTab==0&&(Id==TEXT("DestinationPrev")||Id==TEXT("DestinationNext")))
        { StepDestination(Id==TEXT("DestinationPrev")?-1:1); }
        else if (PreparationTab==0&&Id.StartsWith(TEXT("Expedition_")))
        {
            const FName Destination(*Id.Mid(11));
            if(RogueDestinationLayout::Catalog().ContainsByPredicate([Destination](const auto& Entry){return Entry.Id==Destination;}))
            {
                DestinationPreviewMap=Destination;
                // Locked portraits remain inspectable; only unlocked maps can
                // become the expedition used by Enter.
                if(Progression&&Progression->IsExpeditionUnlocked(Destination))Game->SelectExpedition(Destination);
            }
        }
        else if (Id == TEXT("Start") && Progression && PreparationTab == 0 && !Progression->HasAnyPendingReroll() && (DestinationPreviewMap.IsNone() || Progression->IsExpeditionUnlocked(DestinationPreviewMap)))
        {
            bPauseSettings = false;
            if(Game->IsPoolDestinationSession())
            { if(Game->BeginDescentFromPool())FRogueAudio::Play(this,TEXT("Embark")); }
            else
            { Game->StartRun();if (Game->Phase == ERoguePhase::Playing) FRogueAudio::Play(this,TEXT("Embark")); }
        }
        else if (Progression && (PreparationTab == 1 || PreparationTab == 5)) HandleGearClick(Id);
        else if (Progression && PreparationTab==8) HandleDealerClick(Id,Progression);
        else if (Progression && PreparationTab==9) HandleQuestClick(Id,Progression);
        else if (Progression && PreparationTab>=6) HandleSanctuaryUpgradeClick(Id,Progression);
        else if (Progression && PreparationTab == 4) HandleCharacterMenuClick(Id,Progression);
        else if (Progression && PreparationTab == 2) HandleTalentClick(Id,Progression,false);
    }
    else if (Game->Phase == ERoguePhase::ChoosingBoon && Id.StartsWith(TEXT("GiftAction_")))
    {
        HandleBlessingAction(FName(*Id.Mid(11)));
    }
    else if (Game->Phase == ERoguePhase::ChoosingBoon && Id.StartsWith(TEXT("Boon")))
    {
        const int32 Choice = FCString::Atoi(*Id.Mid(4));
        HandleBlessingCard(Choice);
    }
    else if (Game->Phase == ERoguePhase::Playing && Id == TEXT("Pause")) { Game->TogglePause(); FRogueAudio::Play(this,TEXT("Menu")); }
    else if (Game->Phase == ERoguePhase::Paused)
    {
        if (Id == TEXT("InspectRun") && !bPauseSettings) Game->ToggleRunOverview();
        else if (Id == TEXT("PauseSettings")) {bPauseSettings = true;ResetSettingsMenu();}
        else if (Id == TEXT("Resume") && !bPauseSettings) { Game->TogglePause(); FRogueAudio::Play(this,TEXT("Menu")); }
        else if (Id == TEXT("EndDescent") && !bPauseSettings) { Game->TogglePause(); Game->EndRun(false); }
    }
    else if ((Game->Phase == ERoguePhase::Victory || Game->Phase == ERoguePhase::Defeat) && Id == TEXT("Return"))
    {
        bPauseSettings = false;
        Game->ReturnToPreparation();
        FRogueAudio::Play(this,TEXT("Menu"));
    }
}
