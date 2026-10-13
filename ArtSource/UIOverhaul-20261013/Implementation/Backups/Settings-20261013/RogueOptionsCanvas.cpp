#include "RogueHUD.h"
#include "RogueSettings.h"
#include "RogueDisplaySettings.h"
#include "RogueGameMode.h"
#include "RoguePlayerController.h"
#include "RogueInputBindings.h"
#include "RogueAudio.h"
#include "RogueSelectionStyle.h"
#include "RogueTelemetrySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/Canvas.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ScopeExit.h"

namespace RogueOptionsUI
{
    const FLinearColor Ivory(.95f,.90f,.82f,1),Amber(1.f,.58f,.27f,1),Bronze(.48f,.29f,.13f,1),Muted(.60f,.56f,.50f,1);
    const TCHAR* Categories[]={TEXT("Gameplay"),TEXT("Loot Filter"),TEXT("Controls"),TEXT("Accessibility"),TEXT("Display"),TEXT("Graphics"),TEXT("Audio"),TEXT("Text"),TEXT("Playtest data")};
    const TCHAR* CategoryHelp[]={TEXT("Combat numbers and expedition viewing distance."),TEXT("Choose which equipment labels appear on the ground."),TEXT("View controls and change keyboard bindings."),TEXT("Cursor visibility and camera movement."),TEXT("Screen resolution, window mode and synchronization."),TEXT("Optional flashes and decorative effects."),TEXT("Game audio levels."),TEXT("Reading size, with a live preview."),TEXT("Optional sharing and report delivery status.")};
    const FName Keys[]={TEXT("MasterVolume"),TEXT("SoundEffects"),TEXT("CameraZoom"),TEXT("InterfaceText"),TEXT("ImpactFlashes"),TEXT("CameraShake"),TEXT("CursorSize")};
    float Fraction(const URogueSettings* P,int32 Index)
    {
        switch(Index){case 0:return P->MasterVolume;case 1:return P->SoundEffectsVolume;case 2:return (1500.f-P->CameraWidth)/740.f;
            case 3:return (P->InterfaceScale-1.f)/.35f;case 4:return P->CombatEffectsScale;case 5:return P->CameraShakeScale;default:return (P->CursorScale-.75f)/1.25f;}
    }
    void SetFraction(URogueSettings* P,int32 Index,float Value)
    {
        Value=FMath::Clamp(Value,0.f,1.f);
        switch(Index){case 0:P->SetMasterVolume(Value);break;case 1:P->SetSoundEffectsVolume(Value);break;
            case 2:P->SetCameraWidth(1500.f-Value*740.f);break;case 3:P->SetInterfaceScale(1.f+Value*.35f);break;
            case 4:P->SetCombatEffectsScale(Value);break;case 5:P->SetCameraShakeScale(Value);break;case 6:P->SetCursorScale(.75f+Value*1.25f);break;}
    }
    bool ActivationHeld(APlayerController* PC)
    {
        if(!PC)return false;
        for(const FKey& K:{EKeys::LeftMouseButton,EKeys::Enter,EKeys::SpaceBar,EKeys::Escape,EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right})
            if(PC->IsInputKeyDown(K))return true;
        return false;
    }
}

bool ARogueHUD::IsSettingsMenuOpen() const
{
    const auto* G=Mode();
    return bLaunchSettings||(G&&((G->Phase==ERoguePhase::Preparation&&G->bSanctuaryMenuOpen&&PreparationTab==3)||(G->Phase==ERoguePhase::Paused&&bPauseSettings)));
}
void ARogueHUD::ResetSettingsMenu()
{
    SettingsPage=-1;SettingsFocus=0;SettingsResolutionPage=0;bSettingsQuitConfirm=false;bTelemetrySettings=false;
    DraggedSetting=FocusedSetting=NAME_None;SettingsHeldAxis=0;
    SettingsActions.Reset();SettingsRegions.Reset();SettingsSliderTracks.Reset();SettingsHelp.Reset();
    bSettingsKeyboardFocus=false;bSettingsInputDrain=true;SettingsActionFrame=GFrameCounter;
    if(auto* PC=Cast<ARoguePlayerController>(PlayerOwner))PC->CancelBindingCapture();
}
void ARogueHUD::ClosePauseSettings()
{
    if(!bPauseSettings)return;
    if(auto* Display=GetGameInstance()?GetGameInstance()->GetSubsystem<URogueDisplaySettings>():nullptr)Display->RevertPreview();
    if(auto* PC=Cast<ARoguePlayerController>(PlayerOwner))PC->CancelBindingCapture();
    bPauseSettings=false;ResetSettingsMenu();
}
void ARogueHUD::SettingsBack()
{
    if(auto* PC=Cast<ARoguePlayerController>(PlayerOwner);PC&&PC->IsBindingCaptureActive()){PC->CancelBindingCapture();return;}
    auto* Display=GetGameInstance()?GetGameInstance()->GetSubsystem<URogueDisplaySettings>():nullptr;
    if(Display&&Display->IsPreviewPending()){Display->RevertPreview();return;}
    if(bSettingsQuitConfirm){bSettingsQuitConfirm=false;SettingsFocus=9;}
    else if(SettingsPage>=0){SettingsFocus=SettingsPage;SettingsPage=-1;bTelemetrySettings=false;}
    else if(bLaunchSettings){bLaunchSettings=false;LaunchFocus=1;bLaunchKeyboardFocus=bSettingsKeyboardFocus;bLaunchInputDrain=true;LaunchActionFrame=GFrameCounter;}
    else if(bPauseSettings)bPauseSettings=false;
    else if(auto* G=Mode();G&&G->Phase==ERoguePhase::Preparation)G->CloseSanctuaryMenu();
    DraggedSetting=FocusedSetting=NAME_None;SettingsActions.Reset();SettingsRegions.Reset();SettingsSliderTracks.Reset();SettingsHelp.Reset();
    bSettingsInputDrain=true;SettingsActionFrame=GFrameCounter;FRogueAudio::Play(this,TEXT("Menu"));
}

void ARogueHUD::DrawSettings(bool bFromPause)
{
    using namespace RogueOptionsUI;
    auto* P=Settings();if(!P||!Canvas)return;
    // Match the reference's 16:9 composition independently of older menus.
    const float PreviousScale=UIScale;const FVector2D PreviousOrigin=UIOrigin,PreviousPointer=Pointer;
    SettingsScale=UIScale=FMath::Min(Canvas->SizeX/1920.f,Canvas->SizeY/1080.f);
    SettingsOrigin=UIOrigin=FVector2D((Canvas->SizeX-1920.f*UIScale)*.5f,(Canvas->SizeY-1080.f*UIScale)*.5f);
    Pointer=(PreviousOrigin+PreviousPointer*PreviousScale-UIOrigin)/UIScale;
    ON_SCOPE_EXIT {UIScale=PreviousScale;UIOrigin=PreviousOrigin;Pointer=PreviousPointer;};
    if(!Pointer.Equals(SettingsLastPointer,.5f))bSettingsKeyboardFocus=false;
    SettingsLastPointer=Pointer;
    SettingsActions.Reset();SettingsRegions.Reset();SettingsSliderTracks.Reset();SettingsHelp.Reset();
    DrawRect(FLinearColor(0,0,0,.52f),0,0,Canvas->SizeX,Canvas->SizeY);
    AddHitBox(FVector2D::ZeroVector,FVector2D(Canvas->SizeX,Canvas->SizeY),TEXT("SettingsBlock"),true,20);
    auto* PC=Cast<ARoguePlayerController>(PlayerOwner);
    auto* Display=GetGameInstance()->GetSubsystem<URogueDisplaySettings>();
    const bool Capturing=PC&&PC->IsBindingCaptureActive(),DisplayModal=Display&&Display->IsPreviewPending();
    const bool Modal=Capturing||DisplayModal||bSettingsQuitConfirm;
    const auto Register=[&](FName Id,FBox2D Bounds,const FString& Help,bool Enabled=true,bool ModalAction=false)
    {
        if(!Enabled||(Modal&&!ModalAction))return false;
        const int32 Index=SettingsActions.Add(Id);SettingsRegions.Add(Id,Bounds);SettingsHelp.Add(Id,Help);
        AddHitBox(UIOrigin+Bounds.Min*UIScale,Bounds.GetSize()*UIScale,Id,true,ModalAction?60:30);
        const bool Focus=bSettingsKeyboardFocus?SettingsFocus==Index:Bounds.IsInsideOrOn(Pointer);
        if(!bSettingsKeyboardFocus&&Focus)SettingsFocus=Index;
        return Focus;
    };
    const auto Diamond=[&](float X,float Y,float Radius,FLinearColor Color)
    {
        for(float Row=-Radius;Row<Radius;Row+=3.f){const float Half=Radius-FMath::Abs(Row+1.5f);if(Half>0)Rect(X-Half,Y+Row,Half*2,3,Color);}
    };
    const auto Frame=[&](float X,float Y,float W,float H,bool Narrow)
    {
        SelectionFrame(X,Y,W,H,false,false,true,Bronze,2,true);
        Border(X+14,Y+14,W-28,H-28,FLinearColor(.15f,.065f,.035f,1),1);
        const float Crest=Narrow?78.f:150.f;const FLinearColor Tint(.42f,.29f,.20f,1);
        Ornament(0,X-Crest*.43f,Y-Crest*.38f,Crest,Crest,Tint);
        Ornament(0,X+W-Crest*.57f,Y-Crest*.38f,Crest,Crest,Tint);
        Line(X+24,Y+19,X+W-24,Y+19,FLinearColor(.36f,.055f,.022f,1),2);
        const float Time=GetLaunchSceneTime();
        for(int32 I=0;I<10;++I)
        {
            const float T=FMath::Fmod(Time*.09f+I*.103f,1.f),PX=X+(I%2?W-5:5),PY=Y+H*(1.f-T);
            Rect(PX,PY,2,3+I%3,FLinearColor(.65f,.20f,.055f,.16f+.22f*FMath::Sin(T*PI)));
        }
    };
    const auto TextButton=[&](FName Id,const FString& Text,float CX,float Y,float W,float H,const FString& Help,bool Enabled=true,bool ModalAction=false,float Size=34.f)
    {
        const bool Focus=Register(Id,FBox2D(FVector2D(CX-W*.5f,Y),FVector2D(CX+W*.5f,Y+H)),Help,Enabled,ModalAction);
        Label(Text,CX,Y+(H-MeasureLineHeight(Size))*.5f,Size,!Enabled?Muted:Focus?Amber:Ivory,W-8,true,H);
        if(Focus&&bSettingsKeyboardFocus){Diamond(CX-W*.5f+8,Y+H*.5f,4,Amber);Diamond(CX+W*.5f-8,Y+H*.5f,4,Amber);}
        return Focus;
    };
    const auto Toggle=[&](FName Id,const FString& Text,bool Value,float X,float Y,float W,const FString& Help)
    {
        const bool Focus=Register(Id,FBox2D(FVector2D(X,Y),FVector2D(X+W,Y+64)),Help+FString(Value?TEXT("  On."):TEXT("  Off.")));
        const float Size=36.f,Height=MeasureLineHeight(Size);
        Label(Text,X+W-78-MeasureLabel(Text,Size),Y+(64-Height)*.5f,Size,Focus?Amber:Ivory,W-78,false,64);
        const float DX=X+W-36,DY=Y+32;
        Diamond(DX,DY,22,FLinearColor(.055f,.03f,.019f,1));Diamond(DX,DY,17,Focus?Amber:Bronze);
        Diamond(DX,DY,12,Value?Amber:FLinearColor(.045f,.025f,.02f,1));
        if(Value)Diamond(DX-2,DY-2,5,FLinearColor(1,.82f,.49f,1));
    };
    const auto Slider=[&](int32 Index,const FString& Text,float Y,const FString& Help)
    {
        const FName Id(*(TEXT("Slider_")+Keys[Index].ToString()));constexpr float X=825,W=600;
        const bool Focus=Register(Id,FBox2D(FVector2D(420,Y),FVector2D(1520,Y+80)),Help);
        SettingsSliderTracks.Add(Keys[Index],FBox2D(FVector2D(X,Y+25),FVector2D(X+W,Y+55)));
        const float Size=38.f,Height=MeasureLineHeight(Size);
        Label(Text,785-MeasureLabel(Text,Size),Y+(80-Height)*.5f,Size,Focus?Amber:Ivory,395,false,80);
        const float Value=Fraction(P,Index),CY=Y+40;
        Rect(X,CY-9,W,18,FLinearColor(.025f,.016f,.012f,1));Border(X,CY-9,W,18,Bronze,2);
        Rect(X+5,CY-4,(W-10)*Value,8,Focus?FLinearColor(1,.65f,.30f,1):FLinearColor(.75f,.37f,.14f,1));
        Diamond(X,CY,13,Bronze);Diamond(X+W,CY,13,Bronze);
        Diamond(X+5+(W-10)*Value,CY,9,Focus?Ivory:Amber);
        if(Index==2)
        {
            const float DefaultX=X+(1500.f-1030.f)/740.f*W;Line(DefaultX,CY+12,DefaultX,CY+20,Muted,1);
            Label(TEXT("Farther"),X,Y+66,20,Muted,150,false,32);Label(TEXT("Closer"),X+W-110,Y+66,20,Muted,120,false,32);
        }
        const FString Number=Index==2?(FMath::IsNearlyEqual(P->CameraWidth,1030.f,4.f)?TEXT("Default"):FString()):
            FString::Printf(TEXT("%.0f%%"),Index==3?P->InterfaceScale*100:Index==6?P->CursorScale*100:Value*100);
        if(Focus||Index==3||Index==6)Label(Number,1500,Y+25,24,Ivory,125,true,48);
    };
    if(SettingsPage<0)
    {
        Frame(730,180,470,760,true);
        Label(TEXT("SETTINGS"),965,237,42,Bronze*FLinearColor(1.6f,1.6f,1.6f,1),390,true,72,true);
        Line(805,309,1125,309,Bronze*.55f,1);
        for(int32 I=0;I<9;++I)TextButton(FName(*FString::Printf(TEXT("SettingsCategory_%d"),I)),Categories[I],965,326+I*53.f,404,53,CategoryHelp[I],true,false,34);
        TextButton(TEXT("SettingsQuit"),TEXT("Quit"),965,855,240,60,TEXT("Exit Chronicles of Styx."));
        Rect(912,925,106,65,FLinearColor::Black);Border(912,925,106,65,Bronze,2);
        TextButton(TEXT("SettingsBack"),TEXT("‹"),965,926,100,60,TEXT("Return to the previous screen."),true,false,45);
    }
    else
    {
        Frame(270,90,1400,900,false);
        const FString Heading=FString(Categories[FMath::Clamp(SettingsPage,0,8)]).ToUpper();FString Spaced;
        for(int32 I=0;I<Heading.Len();++I){if(I)Spaced+=TEXT(" ");Spaced.AppendChar(Heading[I]);}
        Label(Spaced,970,136,46,Bronze*FLinearColor(1.6f,1.6f,1.6f,1),1160,true,85,true);
        Line(600,229,1340,229,Bronze*.5f,1);
        switch(SettingsPage)
        {
        case 0:
            Toggle(TEXT("ToggleDamageNumbers"),TEXT("Normal damage"),P->bShowDamageNumbers,410,278,515,TEXT("Show floating numbers for ordinary damage. Damage is unchanged."));
            Toggle(TEXT("ToggleCriticalNumbers"),TEXT("Critical hits"),P->bShowCriticalNumbers,965,278,515,TEXT("Show floating critical-hit numbers independently of ordinary damage."));
            Toggle(TEXT("ToggleHealingNumbers"),TEXT("Healing"),P->bShowHealingNumbers,410,393,515,TEXT("Show floating healing numbers. Healing is unchanged."));
            Slider(2,TEXT("Camera zoom"),540,TEXT("Adjusts expedition viewing distance. The title and lobby views stay fixed."));break;
        case 1:
        {
            const TCHAR* Names[]={TEXT("Common"),TEXT("Magic"),TEXT("Rare"),TEXT("Unique"),TEXT("Legendary")};
            for(int32 I=0;I<5;++I)Toggle(FName(*FString::Printf(TEXT("ToggleLoot_%d"),I)),FString(TEXT("Hide "))+Names[I]+TEXT(" labels"),!P->ShouldShowGroundItemLabel(ERogueRarity(I)),540,270+I*105.f,590,FString::Printf(TEXT("Hides %s equipment labels on the ground. Items remain visible and available to collect."),Names[I]));break;
        }
        case 2:
        {
            const auto& Definitions=FRogueInputBindings::GetDefinitions();
            for(int32 I=0;I<Definitions.Num();++I)
            {
                const auto& D=Definitions[I];const float X=380+(I/4)*415,Y=287+(I%4)*120;
                const FName Id(*(TEXT("Bind_")+D.Action.ToString()));
                const bool Focus=Register(Id,FBox2D(FVector2D(X,Y),FVector2D(X+397,Y+91)),D.Description+TEXT(" Select to change its keyboard binding."));
                const FString Key=FRogueInputBindings::GetKeyLabel(D.Action);const float KeyW=FMath::Clamp(MeasureLabel(Key,27)+28.f,56.f,160.f),KeyX=X+392-KeyW;
                float NameSize=31.f;
                while(NameSize>23.f&&MeasureLabel(D.Label,NameSize)>385-KeyW-28)NameSize-=.5f;
                Label(D.Label,FMath::Max(X+6,KeyX-24-MeasureLabel(D.Label,NameSize)),Y+18,NameSize,Focus?Amber:Ivory,385-KeyW-28,false,72);
                Rect(KeyX,Y+10,KeyW,60,FLinearColor(.018f,.014f,.012f,1));Border(KeyX,Y+10,KeyW,60,Focus?Amber:Bronze,3);
                Border(KeyX+6,Y+16,KeyW-12,48,FLinearColor(.15f,.09f,.047f,1),1);
                Label(Key,KeyX+KeyW*.5f,Y+15,27,FLinearColor(.83f,.18f,.095f,1),KeyW-12,true,50);
            }
            Label(PC&&PC->IsUsingGamepad()?TEXT("D-pad: navigate     A: select     B: back"):TEXT("Arrow keys: navigate     Enter: select     Escape: back"),970,808,22,Muted,1180,true,58);break;
        }
        case 3:
            Slider(6,TEXT("Cursor size"),283,TEXT("Changes the cursor size immediately, keeping its click point aligned."));
            Toggle(TEXT("ToggleCursorHighlight"),TEXT("Highlight cursor"),P->bHighlightCursor,470,415,525,TEXT("Adds a bright outline around the pointer to make it easier to find."));
            Slider(5,TEXT("Camera shake"),545,TEXT("Adjusts camera movement from impacts. Set to 0% to turn it off."));break;
        case 4:
            if(Display)
            {
                const auto Current=Display->GetCurrent();
                Toggle(TEXT("ToggleVSync"),TEXT("VSync"),Current.bVSync,510,252,400,TEXT("Synchronizes presentation with your display to reduce tearing."));
                Toggle(TEXT("ToggleConfineCursor"),TEXT("Confine cursor"),P->bConfineCursor,1000,252,530,TEXT("Keeps the pointer inside the active game window. Switching applications releases it."));
                const TCHAR* Modes[]={TEXT("Fullscreen"),TEXT("Borderless"),TEXT("Windowed")};
                for(int32 I=0;I<3;++I)
                {
                    const float CX=565+I*405;
                    const bool Focus=TextButton(FName(*FString::Printf(TEXT("DisplayMode_%d"),I)),Modes[I],CX,355,370,67,TEXT("Changes window presentation. Confirm within 15 seconds to keep it."),true,false,29);
                    if(int32(Current.WindowMode)==I){Line(CX-105,419,CX+105,419,Focus?Ivory:Amber,2);Diamond(CX-131,388,6,Amber);}
                }
                const auto Resolutions=Display->GetSupportedResolutions();const int32 Pages=FMath::Max(1,FMath::DivideAndRoundUp(Resolutions.Num(),12));SettingsResolutionPage=FMath::Clamp(SettingsResolutionPage,0,Pages-1);
                for(int32 I=0;I<12&&SettingsResolutionPage*12+I<Resolutions.Num();++I)
                {
                    const int32 R=SettingsResolutionPage*12+I;const auto Size=Resolutions[R];const float CX=665+(I/6)*610,Y=450+(I%6)*60;
                    TextButton(FName(*FString::Printf(TEXT("DisplayResolution_%d"),R)),FString::Printf(TEXT("%d × %d"),Size.X,Size.Y),CX,Y,420,58,
                        Current.WindowMode==ERogueWindowMode::Borderless?TEXT("Borderless uses the desktop resolution. Choose Windowed or Fullscreen to select a resolution."):TEXT("Changes the game's output resolution. Unconfirmed changes revert after 15 seconds."),Current.WindowMode!=ERogueWindowMode::Borderless,false,31);
                    if(Size==Current.Resolution)Diamond(CX-155,Y+29,6,Amber);
                }
                if(Pages>1){TextButton(TEXT("DisplayPrevious"),TEXT("‹"),860,820,75,49,TEXT("Previous resolutions."),SettingsResolutionPage>0);TextButton(TEXT("DisplayNext"),TEXT("›"),1080,820,75,49,TEXT("More resolutions."),SettingsResolutionPage+1<Pages);}
                if(Current.WindowMode==ERogueWindowMode::Borderless)Label(TEXT("Borderless uses your desktop resolution"),970,821,23,Muted,1000,true,44);
                if(!Display->GetLastErrorText().IsEmpty())Label(Display->GetLastErrorText(),970,826,21,Amber,1120,true,44);
            }break;
        case 5:
            Slider(4,TEXT("Impact flashes"),290,TEXT("Adjusts optional flashes, trails, embellishments and title lightning. Essential attacks and warnings remain visible."));
            Label(TEXT("Essential attack and warning effects remain visible."),970,487,29,Muted,1020,true,115);break;
        case 6:
            Slider(0,TEXT("Master volume"),285,TEXT("Adjusts all game audio. Set to 0% to mute everything, including warnings and menu sounds."));
            Slider(1,TEXT("Sound effects"),420,TEXT("Adjusts combat, warnings, pickups and interface sounds. Set to 0% to mute them."));break;
        case 7:
            Slider(3,TEXT("Interface text"),280,TEXT("Makes menu text and descriptions larger. Changes are shown immediately."));
            SelectionFrame(450,472,1040,300,false,false,true,Bronze,1,true);
            Label(TEXT("Chronicles of Styx"),970,510,33,Ivory,950,true,78,true);
            Label(TEXT("Choose your path through the underworld."),970,615,30,Ivory,920,true,120);break;
        case 8:
        {
            auto* Telemetry=GetGameInstance()->GetSubsystem<URogueTelemetrySubsystem>();
            Toggle(TEXT("TogglePlaytestData"),TEXT("Share reports"),Telemetry&&Telemetry->IsSharingEnabled(),480,274,660,TEXT("Optional reporting for runs started with sharing enabled. Turning it off removes unsent uploads."));
            Label(Telemetry?Telemetry->GetStatusText():TEXT("Reporting unavailable"),970,395,29,Ivory,1060,true,105);
            Label(TEXT("Completed runs share your build, upgrades, combat results and their timing, plus a random installation ID, operating system, CPU, graphics card and memory."),440,542,27,Muted,1060,false,145);
            Label(TEXT("Reports go to the developer's Supabase database and Google balance spreadsheet after defeat, victory or End Descent. Offline reports retry later."),440,708,27,Muted,1060,false,140);break;
        }
        }
        if(SettingsPage!=8)
        {
            Rect(411,966,175,55,FLinearColor::Black);Border(411,966,175,55,Bronze,2);
            TextButton(TEXT("SettingsReset"),TEXT("Reset"),498,966,166,55,FString::Printf(TEXT("Restore defaults for %s only."),Categories[SettingsPage]),true,false,29);
        }
        Rect(918,974,106,65,FLinearColor::Black);Border(918,974,106,65,Bronze,2);
        TextButton(TEXT("SettingsBack"),TEXT("‹"),971,975,100,59,TEXT("Return to Settings."),true,false,45);
        Line(550,875,1390,875,Bronze*.5f,1);
        const FName HelpId=SettingsActions.IsValidIndex(SettingsFocus)?SettingsActions[SettingsFocus]:NAME_None;const FString* Description=SettingsHelp.Find(HelpId);
        Label(Description?*Description:FString(CategoryHelp[SettingsPage]),970,895,26,Muted,1140,true,68);
    }
    if(Modal)
    {
        DrawRect(FLinearColor(0,0,0,.65f),0,0,Canvas->SizeX,Canvas->SizeY);Frame(460,300,1000,490,false);
        if(DisplayModal)
        {
            Label(TEXT("KEEP DISPLAY CHANGES?"),960,355,34,Ivory,850,true,90,true);
            Label(FString::Printf(TEXT("Reverting in %d seconds"),FMath::CeilToInt(Display->GetPreviewSecondsRemaining())),960,465,32,Muted,820,true,70);
            TextButton(TEXT("DisplayKeep"),TEXT("Keep changes"),720,620,375,70,TEXT("Keep and save this display configuration."),true,true);
            TextButton(TEXT("DisplayRevert"),TEXT("Revert"),1210,620,300,70,TEXT("Restore the last confirmed configuration."),true,true);
        }
        else if(Capturing)
        {
            Label(TEXT("CHANGE BINDING"),960,355,38,Ivory,850,true,90,true);
            Label(PC->GetBindingCaptureMessage(),960,465,30,Muted,850,true,137);
            TextButton(TEXT("BindingCancel"),TEXT("Cancel  [Esc]"),960,658,450,70,TEXT("Keep the previous binding."),true,true);
        }
        else
        {
            Label(TEXT("QUIT CHRONICLES OF STYX?"),960,355,34,Ivory,880,true,90,true);Label(TEXT("Exit to desktop?"),960,475,32,Muted,820,true,70);
            TextButton(TEXT("SettingsQuitCancel"),TEXT("Back"),720,630,350,70,TEXT("Stay in the game."),true,true);
            TextButton(TEXT("SettingsQuitConfirm"),TEXT("Quit"),1210,630,350,70,TEXT("Exit the game."),true,true);
        }
    }
    if(!SettingsActions.IsEmpty())SettingsFocus=FMath::Clamp(SettingsFocus,0,SettingsActions.Num()-1);
}

void ARogueHUD::SetSettingFromPointer(FName Id)
{
    auto* P=Settings();if(!P)return;const FBox2D* Track=SettingsSliderTracks.Find(Id);if(!Track||!PlayerOwner)return;
    float X,Y;if(!PlayerOwner->GetMousePosition(X,Y))return;const FVector2D Position=(ScreenToCanvas(FVector2D(X,Y))-SettingsOrigin)/SettingsScale;
    const float Value=FMath::RoundToFloat(FMath::Clamp(float((Position.X-Track->Min.X-5)/(Track->GetSize().X-10)),0.f,1.f)*100.f)/100.f;
    for(int32 I=0;I<UE_ARRAY_COUNT(RogueOptionsUI::Keys);++I)if(RogueOptionsUI::Keys[I]==Id){RogueOptionsUI::SetFraction(P,I,Value);return;}
}

bool ARogueHUD::HandleSettingClick(FName Id)
{
    if(!IsSettingsMenuOpen())return false;
    if(Id==TEXT("SettingsBlock")||IsKeywordInputBlocked()||SettingsActionFrame==GFrameCounter)return true;
    auto* P=Settings();if(!P)return true;auto* PC=Cast<ARoguePlayerController>(PlayerOwner);auto* Display=GetGameInstance()->GetSubsystem<URogueDisplaySettings>();const FString Name=Id.ToString();
    if(PC&&PC->IsBindingCaptureActive()){if(Id==TEXT("BindingCancel"))PC->CancelBindingCapture();return true;}
    if(Display&&Display->IsPreviewPending())
    {
        if(Id==TEXT("DisplayKeep"))Display->KeepPreview();else if(Id==TEXT("DisplayRevert")||Id==TEXT("SettingsBack"))Display->RevertPreview();else return true;
        SettingsFocus=0;bSettingsInputDrain=true;SettingsActionFrame=GFrameCounter;return true;
    }
    if(bSettingsQuitConfirm)
    {
        if(Id==TEXT("SettingsQuitConfirm"))UKismetSystemLibrary::QuitGame(this,PlayerOwner,EQuitPreference::Quit,false);
        else if(Id==TEXT("SettingsQuitCancel")||Id==TEXT("SettingsBack"))SettingsBack();return true;
    }
    if(Id==TEXT("SettingsBack")||Id==TEXT("BackPauseSettings")||Id==TEXT("BackPlaytestData")){SettingsBack();return true;}
    if(Name.StartsWith(TEXT("SettingsCategory_")))
    {
        const int32 Page=FCString::Atoi(*Name.Mid(17));if(Page<0||Page>=9)return true;
        SettingsPage=Page;SettingsFocus=0;SettingsResolutionPage=0;bTelemetrySettings=false;DraggedSetting=FocusedSetting=NAME_None;bSettingsInputDrain=true;SettingsActionFrame=GFrameCounter;
        if(Page==4&&Display)
        {
            const int32 CurrentResolution=Display->GetSupportedResolutions().IndexOfByKey(Display->GetCurrent().Resolution);
            if(CurrentResolution!=INDEX_NONE)SettingsResolutionPage=CurrentResolution/12;
        }
        FRogueAudio::Play(this,TEXT("Menu"));return true;
    }
    if(Id==TEXT("SettingsQuit")){bSettingsQuitConfirm=true;SettingsFocus=0;bSettingsInputDrain=true;SettingsActionFrame=GFrameCounter;return true;}
    if(Id==TEXT("SettingsReset")||Id==TEXT("ResetView"))
    {
        DraggedSetting=NAME_None;
        switch(SettingsPage)
        {
        case 0:P->RestoreCategoryDefaults(ERogueSettingsCategory::Gameplay);break;case 1:P->RestoreCategoryDefaults(ERogueSettingsCategory::LootFilter);break;
        case 2:FRogueInputBindings::RestoreDefaults();break;case 3:P->RestoreCategoryDefaults(ERogueSettingsCategory::Accessibility);break;
        case 4:if(Display)Display->ApplyPreview(Display->GetDefaults());P->RestoreCategoryDefaults(ERogueSettingsCategory::Display);SettingsFocus=0;break;
        case 5:P->RestoreCategoryDefaults(ERogueSettingsCategory::Graphics);break;case 6:P->RestoreCategoryDefaults(ERogueSettingsCategory::Audio);break;case 7:P->RestoreCategoryDefaults(ERogueSettingsCategory::Text);break;
        }
        FRogueAudio::Play(this,TEXT("Menu"));return true;
    }
    if(Name.StartsWith(TEXT("Bind_"))){if(PC)PC->BeginBindingCapture(FName(*Name.Mid(5)));SettingsFocus=0;DraggedSetting=NAME_None;return true;}
    if(Name.StartsWith(TEXT("Slider_")))
    {
        FocusedSetting=FName(*Name.Mid(7));
        if(!bSettingsKeyboardFocus&&PlayerOwner)
        {
            float X,Y;const FBox2D* Track=SettingsSliderTracks.Find(FocusedSetting);
            if(Track&&PlayerOwner->GetMousePosition(X,Y))
            {
                const FVector2D Position=(ScreenToCanvas(FVector2D(X,Y))-SettingsOrigin)/SettingsScale;
                // Labels focus the row; only pressing its track starts a drag.
                if(Position.X>=Track->Min.X-14&&Position.X<=Track->Max.X+14)
                {DraggedSetting=FocusedSetting;SetSettingFromPointer(DraggedSetting);}
            }
        }
        return true;
    }
    const bool Down=Name.StartsWith(TEXT("SettingDown_")),Up=Name.StartsWith(TEXT("SettingUp_"));
    if(Down||Up)
    {
        FocusedSetting=FName(*Name.Mid(Down?12:10));
        for(int32 I=0;I<UE_ARRAY_COUNT(RogueOptionsUI::Keys);++I)if(RogueOptionsUI::Keys[I]==FocusedSetting){RogueOptionsUI::SetFraction(P,I,RogueOptionsUI::Fraction(P,I)+(Down?-.05f:.05f));return true;}return true;
    }
    if(Id==TEXT("ToggleDamageNumbers"))P->SetShowDamageNumbers(!P->bShowDamageNumbers);
    else if(Id==TEXT("ToggleCriticalNumbers"))P->SetShowCriticalNumbers(!P->bShowCriticalNumbers);
    else if(Id==TEXT("ToggleHealingNumbers"))P->SetShowHealingNumbers(!P->bShowHealingNumbers);
    else if(Id==TEXT("ToggleCursorHighlight"))P->SetHighlightCursor(!P->bHighlightCursor);
    else if(Id==TEXT("ToggleConfineCursor"))P->SetConfineCursor(!P->bConfineCursor);
    else if(Name.StartsWith(TEXT("ToggleLoot_"))){const int32 I=FCString::Atoi(*Name.Mid(11));if(I>=0&&I<5)P->SetShowGroundItemLabel(ERogueRarity(I),!P->ShouldShowGroundItemLabel(ERogueRarity(I)));}
    else if(Id==TEXT("TogglePlaytestData"))
    {if(auto* Telemetry=GetGameInstance()->GetSubsystem<URogueTelemetrySubsystem>())Telemetry->SetSharingEnabled(!Telemetry->IsSharingEnabled());}
    else if(Display&&(Id==TEXT("ToggleVSync")||Name.StartsWith(TEXT("DisplayMode_"))||Name.StartsWith(TEXT("DisplayResolution_"))))
    {
        auto Next=Display->GetCurrent();if(Id==TEXT("ToggleVSync"))Next.bVSync=!Next.bVSync;
        else if(Name.StartsWith(TEXT("DisplayMode_")))Next.WindowMode=ERogueWindowMode(FMath::Clamp(FCString::Atoi(*Name.Mid(12)),0,2));
        else {const auto Sizes=Display->GetSupportedResolutions();const int32 I=FCString::Atoi(*Name.Mid(18));if(!Sizes.IsValidIndex(I))return true;Next.Resolution=Sizes[I];}
        Display->ApplyPreview(Next);SettingsFocus=0;bSettingsInputDrain=true;SettingsActionFrame=GFrameCounter;
    }
    else if(Id==TEXT("DisplayPrevious")){SettingsResolutionPage=FMath::Max(0,SettingsResolutionPage-1);SettingsFocus=0;}
    else if(Id==TEXT("DisplayNext")){++SettingsResolutionPage;SettingsFocus=0;}
    else return true;
    FRogueAudio::Play(this,TEXT("Menu"));return true;
}
void ARogueHUD::HandleSettingsDrag()
{
    if(!IsSettingsMenuOpen()||!PlayerOwner||IsKeywordInputBlocked()){DraggedSetting=NAME_None;return;}
    if(!DraggedSetting.IsNone()){if(PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton))SetSettingFromPointer(DraggedSetting);else DraggedSetting=NAME_None;}
}
bool ARogueHUD::HandleSettingsInput()
{
    using namespace RogueOptionsUI;
    if(bSettingsInputDrain){if(GFrameCounter!=SettingsActionFrame&&!ActivationHeld(PlayerOwner))bSettingsInputDrain=false;return true;}
    if(!IsSettingsMenuOpen())return false;if(!PlayerOwner)return true;
    if(auto* PC=Cast<ARoguePlayerController>(PlayerOwner);PC&&PC->IsBindingCaptureActive())return true;
    HandleSettingsDrag();
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Escape)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)){SettingsBack();return true;}
    int32 Axis=0;
    if(PlayerOwner->IsInputKeyDown(EKeys::Up)||PlayerOwner->IsInputKeyDown(EKeys::W)||PlayerOwner->IsInputKeyDown(EKeys::Gamepad_DPad_Up)||PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)>.55f)Axis=-1;
    if(PlayerOwner->IsInputKeyDown(EKeys::Down)||PlayerOwner->IsInputKeyDown(EKeys::S)||PlayerOwner->IsInputKeyDown(EKeys::Gamepad_DPad_Down)||PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)<-.55f)Axis=1;
    if(PlayerOwner->IsInputKeyDown(EKeys::Left)||PlayerOwner->IsInputKeyDown(EKeys::Gamepad_DPad_Left))Axis=-2;
    if(PlayerOwner->IsInputKeyDown(EKeys::Right)||PlayerOwner->IsInputKeyDown(EKeys::Gamepad_DPad_Right))Axis=2;
    const double Now=FPlatformTime::Seconds();const bool Initial=Axis!=SettingsHeldAxis,Repeat=Axis!=0&&(Initial||Now>=SettingsRepeatAt);SettingsHeldAxis=Axis;
    if(Repeat)
    {
        SettingsRepeatAt=Now+(Initial?.36:.09);bSettingsKeyboardFocus=true;
        if(FMath::Abs(Axis)==1&&!SettingsActions.IsEmpty())SettingsFocus=(SettingsFocus+Axis+SettingsActions.Num())%SettingsActions.Num();
        else if(FMath::Abs(Axis)==2&&SettingsActions.IsValidIndex(SettingsFocus))
        {
            const FString Id=SettingsActions[SettingsFocus].ToString();
            if(Id.StartsWith(TEXT("Slider_")))HandleSettingClick(FName(*(FString(Axis<0?TEXT("SettingDown_"):TEXT("SettingUp_"))+Id.Mid(7))));
            else if(!SettingsActions.IsEmpty())SettingsFocus=(SettingsFocus+(Axis<0?-1:1)+SettingsActions.Num())%SettingsActions.Num();
        }
    }
    if(PlayerOwner->WasInputKeyJustPressed(EKeys::Tab)&&!SettingsActions.IsEmpty())
    {bSettingsKeyboardFocus=true;const int32 Step=PlayerOwner->IsInputKeyDown(EKeys::LeftShift)||PlayerOwner->IsInputKeyDown(EKeys::RightShift)?-1:1;SettingsFocus=(SettingsFocus+Step+SettingsActions.Num())%SettingsActions.Num();}
    if(SettingsActions.IsValidIndex(SettingsFocus)&&(PlayerOwner->WasInputKeyJustPressed(EKeys::Enter)||PlayerOwner->WasInputKeyJustPressed(EKeys::SpaceBar)||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)))
    {bSettingsKeyboardFocus=true;HandleSettingClick(SettingsActions[SettingsFocus]);}
    return true;
}
