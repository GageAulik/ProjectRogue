#include "RogueHUD.h"
#include "RogueTelemetrySubsystem.h"
#include "RogueGameMode.h"
#include "RogueAudio.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"

bool ARogueHUD::IsStartupTelemetryPromptOpen() const
{
    const auto* Instance = GetGameInstance();
    const auto* Telemetry = Instance ? Instance->GetSubsystem<URogueTelemetrySubsystem>() : nullptr;
    return Telemetry && Telemetry->IsStartupConsentPending();
}

bool ARogueHUD::IsStartupTelemetryInputBlocked() const
{
    return IsStartupTelemetryPromptOpen() || bStartupTelemetryInputDrain;
}

void ARogueHUD::DrawStartupTelemetryPrompt()
{
    const FLinearColor Ivory(.93f,.88f,.77f,1), Muted(.67f,.69f,.65f,1), Gold(.83f,.58f,.25f,1);
    DrawRect(FLinearColor(.006f,.009f,.012f,1),0,0,Canvas->SizeX,Canvas->SizeY);
    DrawMenuBackdrop(3);
    Panel(150,95,1140,720,true);
    Label(TEXT("PLAYTEST DATA & GAME ANALYTICS"),720,150,28,Ivory,970,true,65,true);
    Label(TEXT("Help shape Chronicles of Styx"),720,223,18,Gold,970,true,42);
    Label(TEXT("Share run results to help us balance the game. Uploads start when a run ends: defeat, victory or End Descent."),240,294,16,Ivory,960,false,72);
    Label(TEXT("Includes game version, gear, talents, powers, upgrades, combat results and their timing."),240,383,16,Muted,960,false,65);
    Label(TEXT("Also includes a random installation ID, operating system, CPU, graphics card and memory."),240,459,16,Muted,960,false,65);
    Label(TEXT("Sent to the developer's Supabase database and Google balance spreadsheet. You can change your choice in Settings > Playtest data."),240,535,16,Muted,960,false,88);
    Label(TEXT("Sharing is optional. You can play with either choice."),720,637,15,Ivory,960,true,39);
    const auto* Instance = GetGameInstance();
    const auto* Telemetry = Instance ? Instance->GetSubsystem<URogueTelemetrySubsystem>() : nullptr;
    const bool Ready = Telemetry && Telemetry->AreSharingPreferencesLoaded();
    Button(TEXT("StartupTelemetryAccept"),TEXT("I accept"),240,690,430,62,Ready);
    Button(TEXT("StartupTelemetryDecline"),TEXT("I decline"),770,690,430,62,Ready);
    if (Ready && StartupTelemetryFocus != INDEX_NONE)
        Border(StartupTelemetryFocus == 0 ? 236 : 766,686,438,70,Gold,2);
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
    const FLinearColor Ivory(.93f,.88f,.77f,1),Muted(.67f,.69f,.65f,1);
    auto* Instance=GetGameInstance();
    auto* Telemetry=Instance?Instance->GetSubsystem<URogueTelemetrySubsystem>():nullptr;
    const bool Enabled=Telemetry&&Telemetry->IsSharingEnabled();
    Panel(150,190,1140,628,true);
    Art(TEXT("MenuOptions"),175,208,82,82);
    Label(TEXT("Playtest data"),278,219,24,Ivory,904,false,45,true);
    Label(TEXT("Help us balance Chronicles of Styx."),280,262,14,Muted,887,false,38);
    Button(TEXT("TogglePlaytestData"),Enabled?TEXT("SHARE REPORTS: ON"):TEXT("SHARE REPORTS: OFF"),185,325,440,48,Telemetry!=nullptr,Enabled);
    Label(Telemetry?Telemetry->GetStatusText():TEXT("Reporting is unavailable."),185,394,15,Ivory,1040,false,58);
    Label(TEXT("When enabled before a run, uploads start when it ends: defeat, victory or End Descent."),185,475,15,Ivory,1040,false,58);
    Label(TEXT("Reports include your build, upgrades, combat results and their timing."),185,543,14,Muted,1040,false,54);
    Label(TEXT("A random installation ID, operating system, CPU, graphics card and memory identify the computer used."),185,604,14,Muted,1040,false,70);
    Label(TEXT("Reports go to the developer's Supabase database and Google balance spreadsheet. Offline reports retry later. Turning sharing off removes unsent uploads."),185,682,13,Muted,1040,false,72);
    Button(TEXT("BackPlaytestData"),TEXT("BACK TO OPTIONS"),185,773,330,36);
}
