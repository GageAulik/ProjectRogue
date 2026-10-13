#include "RogueLaunchFlow.h"
#include "RogueHUD.h"
#include "RogueAudio.h"
#include "RogueGameMode.h"
#include "RogueTelemetrySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
URogueLaunchSubsystem* Launch(const ARogueHUD* HUD)
{
    UGameInstance* Instance = HUD ? HUD->GetGameInstance() : nullptr;
    return Instance ? Instance->GetSubsystem<URogueLaunchSubsystem>() : nullptr;
}

bool ConsentPending(const UObject* Context)
{
    const UWorld* World = Context ? Context->GetWorld() : nullptr;
    const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
    const auto* Telemetry = Instance ? Instance->GetSubsystem<URogueTelemetrySubsystem>() : nullptr;
    return Telemetry && Telemetry->IsStartupConsentPending();
}

bool ActivationHeld(const APlayerController* PC)
{
    return PC && (PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::Enter)
        || PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom));
}

}

void FRogueLaunchFlowState::Enter(ERogueLaunchPhase Next)
{
    Phase = Next;
    PhaseStartedAt = Clock;
}

void FRogueLaunchFlowState::BeginOnce(double Now, bool bSkip)
{
    if (bStarted) return;
    bStarted = true;
    Clock = StartedAt = PhaseStartedAt = FMath::IsFinite(Now) ? Now : 0.;
    Phase = bSkip ? ERogueLaunchPhase::Complete : ERogueLaunchPhase::StudioSplash;
}

void FRogueLaunchFlowState::Update(double Now, bool bConsentInputBlocked)
{
    if (!bStarted) return;
    if (FMath::IsFinite(Now)) Clock = FMath::Max(Clock, Now);
    switch (Phase)
    {
    case ERogueLaunchPhase::StudioSplash:
        if (PhaseElapsed() >= StudioDuration)
            Enter(bConsentInputBlocked ? ERogueLaunchPhase::AwaitingConsent : ERogueLaunchPhase::MainMenu);
        break;
    case ERogueLaunchPhase::AwaitingConsent:
        if (!bConsentInputBlocked) Enter(ERogueLaunchPhase::MainMenu);
        break;
    case ERogueLaunchPhase::Rising:
        if (PhaseElapsed() >= RiseDuration) Enter(ERogueLaunchPhase::LobbyReveal);
        break;
    case ERogueLaunchPhase::LobbyReveal:
        if (PhaseElapsed() >= LobbyRevealDuration) Enter(ERogueLaunchPhase::Complete);
        break;
    default: break;
    }
}

bool FRogueLaunchFlowState::Play(double Now)
{
    if (Phase != ERogueLaunchPhase::MainMenu) return false;
    if (FMath::IsFinite(Now)) Clock = FMath::Max(Clock, Now);
    Enter(ERogueLaunchPhase::Rising);
    return true;
}

float FRogueLaunchFlowState::RiseProgress() const
{
    if (Phase == ERogueLaunchPhase::LobbyReveal || Phase == ERogueLaunchPhase::Complete) return 1.f;
    return Phase == ERogueLaunchPhase::Rising ? FMath::Clamp(PhaseElapsed()/RiseDuration,0.f,1.f) : 0.f;
}

float FRogueLaunchFlowState::LobbyFadeOpacity() const
{
    if (Phase != ERogueLaunchPhase::LobbyReveal) return 0.f;
    const float T = FMath::Clamp(PhaseElapsed()/LobbyRevealDuration,0.f,1.f);
    return 1.f - T*T*(3.f-2.f*T);
}

bool RogueLaunchFlow::ShouldSkipLaunch(const TCHAR* CommandLine, bool bAutomatedEngine)
{
    // A dedicated launch audit exercises this very sequence. Old world/UI
    // audits retain their existing direct entry and never acquire a new gate.
    if (FParse::Param(CommandLine,TEXT("RogueLaunchAudit"))
        || FParse::Param(CommandLine,TEXT("RogueSettingsMenuAudit"))) return false;
    if (bAutomatedEngine || FParse::Param(CommandLine,TEXT("RogueSkipLaunch"))
        || FParse::Param(CommandLine,TEXT("RogueSmoke"))
        || FParse::Param(CommandLine,TEXT("RogueBalance"))
        || FParse::Param(CommandLine,TEXT("RogueArtPreview"))) return true;
    const TCHAR* Cursor = CommandLine;
    FString Token;
    while (FParse::Token(Cursor,Token,false))
    {
        if (!Token.StartsWith(TEXT("-"))) continue;
        Token.RightChopInline(1);
        FString Switch, Value;
        if (!Token.Split(TEXT("="),&Switch,&Value)) Switch = Token;
        if (Switch.StartsWith(TEXT("Rogue")) && Switch.EndsWith(TEXT("Audit"))) return true;
    }
    return false;
}

void URogueLaunchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    const TCHAR* CommandLine = FCommandLine::Get();
    bSkip = RogueLaunchFlow::ShouldSkipLaunch(CommandLine,
        GIsAutomationTesting || IsRunningCommandlet() || FApp::IsUnattended() || FApp::IsBenchmarking());
    bAuditClock = (FParse::Param(CommandLine,TEXT("RogueLaunchAudit"))
        && FParse::Param(CommandLine,TEXT("RogueLaunchFixedCapture")))
        || (FParse::Param(CommandLine,TEXT("RogueSettingsMenuAudit"))
        && FParse::Param(CommandLine,TEXT("RogueSettingsFixedCapture")));
    if (bSkip) State.BeginOnce(0.,true);
}

double URogueLaunchSubsystem::Now() const
{
    return bAuditClock ? AuditClock : State.bStarted ? State.Clock : FPlatformTime::Seconds();
}

void URogueLaunchSubsystem::Update(bool bConsentInputBlocked)
{
    const bool bPreviouslyStarted = State.bStarted;
    State.BeginOnce(Now(),bSkip);
    double PresentationTime = State.Clock;
    if (bAuditClock) PresentationTime = AuditClock;
    else if (bPreviouslyStarted)
    {
        // Asset loads, software readbacks and unfocused-window stalls must
        // never consume a fade before the player can actually see it.
        const float FrameDelta = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
        if (FMath::IsFinite(FrameDelta)) PresentationTime += FMath::Clamp(FrameDelta,0.f,.1f);
    }
    State.Update(PresentationTime,bConsentInputBlocked);
}

bool URogueLaunchSubsystem::Play()
{
    return State.Play(State.Clock);
}

void URogueLaunchSubsystem::AdvanceAuditPresentation(float DeltaSeconds)
{
    if (!bAuditClock || !FMath::IsFinite(DeltaSeconds)) return;
    AuditClock += FMath::Max(0.f,DeltaSeconds);
    const auto* Telemetry = GetGameInstance()->GetSubsystem<URogueTelemetrySubsystem>();
    const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const auto* HUD = PC ? Cast<ARogueHUD>(PC->GetHUD()) : nullptr;
    Update((Telemetry && Telemetry->IsStartupConsentPending()) || (HUD && HUD->IsStartupTelemetryInputBlocked()));
}

ERogueLaunchPhase ARogueHUD::GetLaunchPhase() const
{
    const auto* Flow = Launch(this);
    return Flow ? Flow->GetState().Phase : ERogueLaunchPhase::Complete;
}

bool ARogueHUD::IsLaunchInputBlocked() const
{
    const auto* Flow = Launch(this);
    return Flow && Flow->GetState().BlocksLobbyInput();
}

float ARogueHUD::GetLaunchPhaseElapsed() const { const auto* Flow=Launch(this);return Flow?Flow->GetState().PhaseElapsed():0.f; }
float ARogueHUD::GetLaunchSceneTime() const { const auto* Flow=Launch(this);return Flow?Flow->GetState().SceneTime():0.f; }
float ARogueHUD::GetLaunchRiseProgress() const { const auto* Flow=Launch(this);return Flow?Flow->GetState().RiseProgress():0.f; }
float ARogueHUD::GetLaunchLobbyFadeOpacity() const { const auto* Flow=Launch(this);return Flow?Flow->GetState().LobbyFadeOpacity():0.f; }

bool ARogueHUD::HandleLaunchClick(FName Id)
{
    if (!IsLaunchInputBlocked()) return bLaunchInputDrain;
    if (GetLaunchPhase() != ERogueLaunchPhase::MainMenu || bStartupTelemetryInputDrain
        || bLaunchInputDrain || GetLaunchPhaseElapsed() < .25f || LaunchActionFrame == GFrameCounter) return true;
    if (bLaunchSettings)
    {
        if (HandleSettingClick(Id)) LaunchActionFrame = GFrameCounter;
        return true;
    }
    if (Id == TEXT("LaunchPlay"))
    {
        if (auto* Flow=Launch(this);Flow && Flow->Play())
        {
            // Reveal the existing, already loaded lobby without starting a run
            // or rebuilding its world, character, progression or camera.
            if (auto* Game=Mode()) Game->CloseSanctuaryMenu();
            bLaunchInputDrain = true;
            LaunchActionFrame = GFrameCounter;
            FRogueAudio::Play(this,TEXT("Menu"));
        }
    }
    else if (Id == TEXT("LaunchSettings"))
    {
        bLaunchSettings = true;
        ResetSettingsMenu();
        LaunchActionFrame = GFrameCounter;
        bLaunchInputDrain = true;
        FRogueAudio::Play(this,TEXT("Menu"));
    }
    else if (Id == TEXT("LaunchQuit"))
    {
        LaunchActionFrame = GFrameCounter;
        UKismetSystemLibrary::QuitGame(this,PlayerOwner,EQuitPreference::Quit,false);
    }
    return true;
}

bool ARogueHUD::HandleLaunchInput(float DeltaTime)
{
    auto* Flow = Launch(this);
    if (!Flow) return false;
    const ERogueLaunchPhase PreviousPhase = Flow->GetState().Phase;
    Flow->Update(ConsentPending(this) || bStartupTelemetryInputDrain);
    const ERogueLaunchPhase Phase = GetLaunchPhase();
    if (bStartupTelemetryInputDrain)
    {
        HandleStartupTelemetryInput();
        Flow->Update(ConsentPending(this) || bStartupTelemetryInputDrain);
        return true;
    }
    if (Phase == ERogueLaunchPhase::AwaitingConsent)
    {
        HandleStartupTelemetryInput();
        Flow->Update(ConsentPending(this) || bStartupTelemetryInputDrain);
        return true;
    }
    if (PreviousPhase != Phase && Phase == ERogueLaunchPhase::MainMenu)
    {
        bLaunchInputDrain = true;
        LaunchActionFrame = GFrameCounter;
    }
    if (bLaunchInputDrain)
    {
        if (GFrameCounter != LaunchActionFrame && !ActivationHeld(PlayerOwner)) bLaunchInputDrain = false;
        return true;
    }
    if (Phase == ERogueLaunchPhase::Complete) return false;
    if (Phase != ERogueLaunchPhase::MainMenu || !PlayerOwner || GetLaunchPhaseElapsed() < .25f) return true;
    if (bLaunchSettings)
    {
        HandleSettingsInput();
        return true;
    }

    const bool Up = PlayerOwner->WasInputKeyJustPressed(EKeys::Up) || PlayerOwner->WasInputKeyJustPressed(EKeys::W)
        || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up);
    const bool Down = PlayerOwner->WasInputKeyJustPressed(EKeys::Down) || PlayerOwner->WasInputKeyJustPressed(EKeys::S)
        || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down) || PlayerOwner->WasInputKeyJustPressed(EKeys::Tab);
    const float Stick = PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
    const int32 Axis = Stick>.55f?-1:Stick<-.55f?1:0;
    int32 Direction = Down?1:Up?-1:Axis!=0&&Axis!=LaunchHeldVerticalAxis?Axis:0;
    LaunchHeldVerticalAxis = Axis;
    const bool Confirm = PlayerOwner->WasInputKeyJustPressed(EKeys::Enter) || PlayerOwner->WasInputKeyJustPressed(EKeys::SpaceBar)
        || PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
    if (Direction)
    {
        LaunchFocus = (LaunchFocus+Direction+3)%3;
        bLaunchKeyboardFocus = true;
        FRogueAudio::Play(this,TEXT("UIHover"));
    }
    if (Confirm)
    {
        const FName Actions[]={TEXT("LaunchPlay"),TEXT("LaunchSettings"),TEXT("LaunchQuit")};
        HandleLaunchClick(Actions[FMath::Clamp(LaunchFocus,0,2)]);
    }
    return true;
}

void ARogueHUD::DrawLaunchSettingsFocus()
{
    // All entry points now use the settings panel's shared row focus drawing.
}
