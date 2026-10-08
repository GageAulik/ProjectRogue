#include "RogueHUD.h"
#include "RogueSettings.h"
#include "RogueGameMode.h"
#include "RogueAudio.h"
#include "RogueSelectionStyle.h"
#include "RogueTelemetrySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace RogueOptionsUI
{
    const FLinearColor Ivory=RogueSelectionStyle::Ivory,Gold=RogueSelectionStyle::Gold,Muted=RogueSelectionStyle::Muted;
    constexpr float TrackX=858.f,TrackWidth=300.f;
    const FName Keys[]={TEXT("MasterVolume"),TEXT("SoundEffects"),TEXT("CameraZoom"),TEXT("InterfaceText"),TEXT("ImpactFlashes"),TEXT("CameraShake")};
    float Fraction(const URogueSettings* P,int32 Index)
    {
        switch(Index){case 0:return P->MasterVolume;case 1:return P->SoundEffectsVolume;case 2:return (1500.f-P->CameraWidth)/740.f;
            case 3:return (P->InterfaceScale-1.f)/.35f;case 4:return P->CombatEffectsScale;default:return P->CameraShakeScale;}
    }
    void SetFraction(URogueSettings* P,int32 Index,float Value)
    {
        Value=FMath::Clamp(Value,0.f,1.f);
        switch(Index){case 0:P->SetMasterVolume(Value);break;case 1:P->SetSoundEffectsVolume(Value);break;
            case 2:P->SetCameraWidth(1500.f-Value*740.f);break;case 3:P->SetInterfaceScale(1.f+Value*.35f);break;
            case 4:P->SetCombatEffectsScale(Value);break;default:P->SetCameraShakeScale(Value);break;}
    }
}

void ARogueHUD::DrawSettings(bool bFromPause)
{
    using namespace RogueOptionsUI;
    if(bFromPause)
    {
        DrawRect(FLinearColor(0,0,0,.88f),0,0,Canvas->SizeX,Canvas->SizeY);
        DrawMenuBackdrop(4);
        Label(TEXT("SETTINGS"),105,109,32,Ivory,840,false,48,true);
        Button(TEXT("BackPauseSettings"),TEXT("BACK  [ESC]"),1108,111,238,40);
    }
    auto* P=Settings();if(!P)return;
    if(bTelemetrySettings){DrawTelemetrySettings();return;}
    Panel(150,190,1140,628);
    const float HeadingHeight=MeasureLineHeight(20,true),CaptionHeight=MeasureLineHeight(11),GroupHeight=MeasureLineHeight(12,true);
    Label(TEXT("AUDIO & VIEW"),185,210,20,Gold,650,false,HeadingHeight+2.f,true);
    Label(TEXT("Preferences save automatically"),185,214.f+HeadingHeight,11,Muted,650,false,CaptionHeight+2.f);
    const float AudioY=222.f+HeadingHeight+CaptionHeight;
    Label(TEXT("AUDIO"),185,AudioY,12,Gold,450,false,GroupHeight+2.f,true);
    const TCHAR* Names[]={TEXT("Master volume"),TEXT("Sound effects"),TEXT("Camera zoom"),TEXT("Interface text"),TEXT("Impact flashes"),TEXT("Camera shake")};
    const TCHAR* Details[]={TEXT("All game audio."),TEXT("Combat, warnings, pickups and interface sounds."),TEXT("Farther view to closer view."),TEXT("Adjust reading size."),TEXT("Decorative flashes; zero turns them off."),TEXT("Impact motion; zero keeps the view still.")};
    const float NameHeight=MeasureLineHeight(16),DetailLineHeight=MeasureLineHeight(11);
    const auto DescriptionHeight=[&](const FString& Text)
    {
        TArray<FString> Words;Text.ParseIntoArrayWS(Words);FString Line;int32 Lines=1;
        for(const auto& Word:Words)
        {
            const FString Next=Line.IsEmpty()?Word:Line+TEXT(" ")+Word;
            if(!Line.IsEmpty()&&MeasureLabel(Next,11)>326.f){++Lines;Line=Word;}else Line=Next;
        }
        return Lines*DetailLineHeight;
    };
    float RowY=AudioY+GroupHeight+8.f;
    for(int32 I=0;I<6;++I)
    {
        if(I==2)
        {
            Line(180,RowY+3.f,1260,RowY+3.f,Gold,.8f);
            Label(TEXT("VIEW & EFFECTS"),185,RowY+8.f,12,Gold,450,false,GroupHeight+2.f,true);
            RowY+=GroupHeight+16.f;
        }
        const float DetailHeight=DescriptionHeight(Details[I]),RowHeight=FMath::Max(37.f,FMath::Max(NameHeight,DetailHeight));
        const float Y=RowY;RowY+=RowHeight+6.f;const FName Id=Keys[I];const float FractionValue=Fraction(P,I);
        const float ControlCenter=Y+RowHeight*.5f,TrackY=ControlCenter-8.f;
        Label(Names[I],185,ControlCenter-NameHeight*.5f,16,Ivory,220,false,NameHeight+2.f);
        Label(Details[I],430,ControlCenter-DetailHeight*.5f,11,Muted,328,false,DetailHeight+2.f);
        const bool Hover=FBox2D(FVector2D(TrackX-9,Y),FVector2D(TrackX+TrackWidth+9,Y+RowHeight)).IsInsideOrOn(Pointer);
        SelectionFrame(TrackX,TrackY,TrackWidth,16,Hover,FocusedSetting==Id,true,RogueSelectionStyle::Bronze,2.f);
        Rect(TrackX+4,TrackY+5,(TrackWidth-8)*FractionValue,6,FLinearColor(.58f,.39f,.12f,1));
        const float ThumbX=TrackX+4+(TrackWidth-8)*FractionValue;
        SelectionFrame(ThumbX-8,TrackY-7,16,30,Hover,FocusedSetting==Id,true,RogueSelectionStyle::Gold,2.f);
        AddHitBox(UIOrigin+FVector2D(TrackX-9,Y)*UIScale,FVector2D(TrackWidth+18,RowHeight)*UIScale,FName(*(TEXT("Slider_")+Id.ToString())),true);
        if(bLaunchSettings)LaunchSettingsRegions.Add(FName(*(TEXT("Slider_")+Id.ToString())),FBox2D(FVector2D(TrackX-9,Y),FVector2D(TrackX+TrackWidth+9,Y+RowHeight)));
        const FString Value=I==2?FString::Printf(TEXT("%.2fx"),1800.f/P->CameraWidth):I==3?FString::Printf(TEXT("%.0f%%"),P->InterfaceScale*100):FString::Printf(TEXT("%.0f%%"),FractionValue*100);
        const float ValueHeight=MeasureLineHeight(17);
        Label(Value,1210,ControlCenter-ValueHeight*.5f,17,Ivory,90,true,ValueHeight+2.f);
        Button(FName(*(TEXT("SettingDown_")+Id.ToString())),TEXT("−"),784,ControlCenter-18.5f,42,37,FractionValue>0);
        Button(FName(*(TEXT("SettingUp_")+Id.ToString())),TEXT("+"),1240,ControlCenter-18.5f,38,37,FractionValue<1);
    }
    // Reserve the footer from the panel's real interior bottom. Reading scale
    // may increase line height, but it cannot push actions below the surface.
    constexpr float ActionY=770.f;
    const float LegendHeight=MeasureLineHeight(12),LegendY=ActionY-LegendHeight-8.f;
    const float ToggleY=LegendY-51.f,NumbersHeight=MeasureLineHeight(17),NumbersY=ToggleY-NumbersHeight-8.f;
    Label(TEXT("Combat numbers"),185,NumbersY,17,Ivory,450,false,NumbersHeight+2.f);
    const TCHAR* ToggleIds[]={TEXT("ToggleDamageNumbers"),TEXT("ToggleCriticalNumbers"),TEXT("ToggleHealingNumbers")};
    const TCHAR* ToggleNames[]={TEXT("Normal damage"),TEXT("Critical hits"),TEXT("Healing")};
    const bool ToggleValues[]={P->bShowDamageNumbers,P->bShowCriticalNumbers,P->bShowHealingNumbers};
    for(int32 I=0;I<3;++I)
        Button(FName(ToggleIds[I]),FString::Printf(TEXT("%s: %s"),ToggleNames[I],ToggleValues[I]?TEXT("ON"):TEXT("OFF")),184+I*370,ToggleY,338,43,true,ToggleValues[I]);
    Label(TEXT("White damage · Red critical hits · Green healing"),185,LegendY,12,Muted,1050,false,LegendHeight+2.f);
    Button(TEXT("ResetView"),TEXT("RESTORE DEFAULTS"),184,ActionY,330,36);
    Button(TEXT("OpenPlaytestData"),TEXT("PLAYTEST DATA"),535,ActionY,276,36);
}

void ARogueHUD::SetSettingFromPointer(FName Id)
{
    auto* P=Settings();if(!P)return;
    for(int32 I=0;I<6;++I)if(RogueOptionsUI::Keys[I]==Id)
    {
        const float Value=FMath::RoundToFloat(FMath::Clamp(float((Pointer.X-RogueOptionsUI::TrackX-4)/(RogueOptionsUI::TrackWidth-8)),0.f,1.f)*100.f)/100.f;
        RogueOptionsUI::SetFraction(P,I,Value);return;
    }
}

bool ARogueHUD::HandleSettingClick(FName Id)
{
    if(IsKeywordInputBlocked())return false;
    auto* P=Settings();if(!P)return false;
    const FString Name=Id.ToString();
    if(Id==TEXT("OpenPlaytestData")||Id==TEXT("BackPlaytestData"))
    {bTelemetrySettings=Id==TEXT("OpenPlaytestData");DraggedSetting=FocusedSetting=NAME_None;FRogueAudio::Play(this,TEXT("Menu"));return true;}
    if(Id==TEXT("TogglePlaytestData"))
    {
        if(auto* Instance=GetGameInstance())if(auto* Telemetry=Instance->GetSubsystem<URogueTelemetrySubsystem>())
            Telemetry->SetSharingEnabled(!Telemetry->IsSharingEnabled());
        FRogueAudio::Play(this,TEXT("Menu"));return true;
    }
    if(Id==TEXT("ResetView")){DraggedSetting=NAME_None;P->RestoreDefaults();FRogueAudio::Play(this,TEXT("Menu"));return true;}
    if(Id==TEXT("ToggleDamageNumbers")||Id==TEXT("ToggleCriticalNumbers")||Id==TEXT("ToggleHealingNumbers"))
    {
        DraggedSetting=FocusedSetting=NAME_None;
        if(Id==TEXT("ToggleDamageNumbers"))P->SetShowDamageNumbers(!P->bShowDamageNumbers);
        else if(Id==TEXT("ToggleCriticalNumbers"))P->SetShowCriticalNumbers(!P->bShowCriticalNumbers);
        else P->SetShowHealingNumbers(!P->bShowHealingNumbers);
        FRogueAudio::Play(this,TEXT("Menu"));return true;
    }
    if(Name.StartsWith(TEXT("Slider_")))
    {DraggedSetting=FocusedSetting=FName(*Name.Mid(7));SetSettingFromPointer(DraggedSetting);FRogueAudio::Play(this,TEXT("Menu"));return true;}
    const bool Down=Name.StartsWith(TEXT("SettingDown_")),Up=Name.StartsWith(TEXT("SettingUp_"));
    if(!Down&&!Up)return false;
    FocusedSetting=FName(*Name.Mid(Down?12:10));
    for(int32 I=0;I<6;++I)if(RogueOptionsUI::Keys[I]==FocusedSetting)
    {RogueOptionsUI::SetFraction(P,I,RogueOptionsUI::Fraction(P,I)+(Down?-.05f:.05f));FRogueAudio::Play(this,TEXT("Menu"));return true;}
    return false;
}

void ARogueHUD::HandleSettingsDrag()
{
    auto* G=Mode();auto* PC=GetOwningPlayerController();
    const bool Visible=bLaunchSettings||(G&&((G->Phase==ERoguePhase::Preparation&&G->bSanctuaryMenuOpen&&PreparationTab==3)||(G->Phase==ERoguePhase::Paused&&bPauseSettings)));
    if(!PC||!Visible||bTelemetrySettings||IsKeywordInputBlocked()){DraggedSetting=NAME_None;return;}
    if(!DraggedSetting.IsNone())
    {
        if(PC->IsInputKeyDown(EKeys::LeftMouseButton))SetSettingFromPointer(DraggedSetting);
        else {DraggedSetting=NAME_None;FRogueAudio::Play(this,TEXT("Menu"));}
    }
    if(!bLaunchSettings&&PC->WasInputKeyJustPressed(EKeys::Left))HandleSettingClick(FName(*(TEXT("SettingDown_")+FocusedSetting.ToString())));
    if(!bLaunchSettings&&PC->WasInputKeyJustPressed(EKeys::Right))HandleSettingClick(FName(*(TEXT("SettingUp_")+FocusedSetting.ToString())));
}
