#include "RogueHUD.h"
#include "RogueTelemetrySubsystem.h"
#include "RogueGameMode.h"
#include "RogueAudio.h"
#include "RogueSelectionStyle.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"

bool ARogueHUD::IsStartupTelemetryPromptOpen() const
{
    const auto* Instance = GetGameInstance();
    const auto* Telemetry = Instance ? Instance->GetSubsystem<URogueTelemetrySubsystem>() : nullptr;
    return Telemetry && Telemetry->IsStartupConsentPending()
        && (GetLaunchPhase()==ERogueLaunchPhase::AwaitingConsent || GetLaunchPhase()==ERogueLaunchPhase::Complete);
}

bool ARogueHUD::IsStartupTelemetryInputBlocked() const
{
    return IsStartupTelemetryPromptOpen() || bStartupTelemetryInputDrain;
}

void ARogueHUD::DrawStartupTelemetryPrompt()
{
    const FLinearColor Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted,Gold=RogueSelectionStyle::Gold;
    DrawRect(FLinearColor::Black,0,0,Canvas->SizeX,Canvas->SizeY);
    DrawMenuBackdrop(3);
    ThemeFrame(ERogueUIFrameRole::Panel,150,95,1140,720);
    MenuHeading(TEXT("PLAYTEST DATA"),TEXT("Optional game analytics"),720,91,740);
    Label(TEXT("Help shape Chronicles of Styx"),720,246,23,Ivory,970,true,48,true);
    Label(TEXT("Share a report when a run ends: defeat, victory or End Descent."),720,305,16,Ivory,960,true,62);
    Line(720,390,720,563,Gold,.8f);
    Label(TEXT("YOUR RUN"),240,389,16,Gold,415,false,34,true);
    Label(TEXT("Game version, gear, talents, powers, upgrades, combat results and their timing."),240,437,15,Muted,415,false,114);
    Label(TEXT("YOUR INSTALLATION"),785,389,16,Gold,415,false,34,true);
    Label(TEXT("A random installation ID, operating system, CPU, graphics card and memory."),785,437,15,Muted,415,false,114);
    Label(TEXT("Sent to the developer's Supabase database and Google balance spreadsheet. Change your choice in Settings > Playtest data."),240,582,14,Muted,960,false,73);
    Label(TEXT("You can play with either choice."),720,655,14,Ivory,960,true,30);
    const auto* Instance = GetGameInstance();
    const auto* Telemetry = Instance ? Instance->GetSubsystem<URogueTelemetrySubsystem>() : nullptr;
    const bool Ready = Telemetry && Telemetry->AreSharingPreferencesLoaded();
    Button(TEXT("StartupTelemetryAccept"),TEXT("I accept"),240,690,430,62,Ready,Ready&&StartupTelemetryFocus==0);
    Button(TEXT("StartupTelemetryDecline"),TEXT("I decline"),770,690,430,62,Ready,Ready&&StartupTelemetryFocus==1);
    Label(Ready ? TEXT("Choose with the mouse, or Tab / arrow keys and Enter.") : TEXT("Loading your sharing preference..."),720,770,13,Muted,980,true,30);
}

bool ARogueHUD::HandleStartupTelemetryClick(FName Id)
{
    if (!IsStartupTelemetryPromptOpen()) return bStartupTelemetryInputDrain;
    auto* Instance = GetGameInstance();
    auto* Telemetry = Instance ? Instance->GetSubsystem<URogueTelemetrySubsystem>() : nullptr;
    if (!Telemetry || !Telemetry->AreSharingPreferencesLoaded()) return true;
    if (Id != TEXT("StartupTelemetryAccept") && Id != TEXT("StartupTelemetryDecline")) return true;
    Telemetry->SetSharingEnabled(Id == TEXT("StartupTelemetryAccept"));
    bStartupTelemetryInputDrain = true;
    StartupTelemetryDecisionFrame = GFrameCounter;
    StartupTelemetryFocus = INDEX_NONE;
    if (!IsLaunchInputBlocked())
        if (auto* Game = Mode()) Game->OpenSanctuaryMenu(0);
    FRogueAudio::Play(this,TEXT("Menu"));
    return true;
}

bool ARogueHUD::HandleStartupTelemetryInput()
{
    if (bStartupTelemetryInputDrain)
    {
        if (!PlayerOwner || GFrameCounter == StartupTelemetryDecisionFrame
            || PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton)
            || PlayerOwner->IsInputKeyDown(EKeys::Enter) || PlayerOwner->IsInputKeyDown(EKeys::SpaceBar)
            || PlayerOwner->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom)) return true;
        bStartupTelemetryInputDrain = false;
        return true; // Drain the release frame before normal menu handling resumes.
    }
    if (!IsStartupTelemetryPromptOpen()) return false;
    if (!PlayerOwner) return true;
    const auto* Instance = GetGameInstance();
    const auto* Telemetry = Instance ? Instance->GetSubsystem<URogueTelemetrySubsystem>() : nullptr;
    if (!Telemetry || !Telemetry->AreSharingPreferencesLoaded()) return true;
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::Tab)) StartupTelemetryFocus = StartupTelemetryFocus == 0 ? 1 : 0;
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::Left) || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left)) StartupTelemetryFocus = 0;
    if (PlayerOwner->WasInputKeyJustPressed(EKeys::Right) || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)) StartupTelemetryFocus = 1;
    if (StartupTelemetryFocus != INDEX_NONE && (PlayerOwner->WasInputKeyJustPressed(EKeys::Enter)
        || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)))
        HandleStartupTelemetryClick(StartupTelemetryFocus == 0 ? TEXT("StartupTelemetryAccept") : TEXT("StartupTelemetryDecline"));
    return true;
}

void ARogueHUD::DrawTelemetrySettings()
{
    const FLinearColor Ivory=RogueSelectionStyle::Ivory,Muted=RogueSelectionStyle::Muted;
    auto* Instance=GetGameInstance();
    auto* Telemetry=Instance?Instance->GetSubsystem<URogueTelemetrySubsystem>():nullptr;
    const bool Enabled=Telemetry&&Telemetry->IsSharingEnabled();
    ThemeFrame(ERogueUIFrameRole::Panel,150,190,1140,628);
    // Settings already owns the screen's painted title. Secondary sections
    // use plain text instead of stacking another laurel banner underneath it.
    float TitleSize=26.f;
    while(TitleSize>14.f&&MeasureLineHeight(TitleSize,true)>42.f)TitleSize-=.5f;
    Label(TEXT("PLAYTEST DATA"),720,238.f-MeasureLineHeight(TitleSize,true)*.5f,TitleSize,Ivory,900,true,42,true);
    Label(TEXT("Help balance Chronicles of Styx"),720,281.f-MeasureLineHeight(14.f)*.5f,14,Muted,900,true,30);
    Button(TEXT("TogglePlaytestData"),Enabled?TEXT("SHARE REPORTS: ON"):TEXT("SHARE REPORTS: OFF"),185,325,460,54,Telemetry!=nullptr,Enabled);
    Label(Telemetry?Telemetry->GetStatusText():TEXT("Reporting is unavailable."),185,410,15,Ivory,460,false,141);
    Label(TEXT("When enabled before a run, uploads start at defeat, victory or End Descent. Offline reports retry later."),185,586,14,Muted,460,false,120);
    Line(690,323,690,721,RogueSelectionStyle::Bronze*.55f);
    Label(TEXT("WHAT IS SHARED"),736,325,16,Ivory,500,false,34,true);
    Label(TEXT("Your build, upgrades, combat results and their timing."),736,380,14,Muted,500,false,70);
    Label(TEXT("A random installation ID, operating system, CPU, graphics card and memory identify the installation used."),736,469,14,Muted,500,false,106);
    Label(TEXT("Sent to the developer's Supabase database and Google balance spreadsheet. Turning sharing off removes unsent uploads."),736,590,14,Muted,500,false,119);
    Button(TEXT("BackPlaytestData"),TEXT("BACK TO OPTIONS"),185,773,330,36);
}
