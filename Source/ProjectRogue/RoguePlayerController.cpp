#include "RoguePlayerController.h"
#include "RogueWorldProjection.h"
#include "RogueLobbyLayout.h"
#include "RogueArtPreviewSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueAudio.h"
#include "RogueSettings.h"
#include "RogueInputBindings.h"
#include "RogueTelemetrySubsystem.h"
#include "RogueProgression.h"
#include "RogueWorldInteraction.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"
#include "GameFramework/InputSettings.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SWindow.h"

ARoguePlayerController::ARoguePlayerController()
{
    PrimaryActorTick.bCanEverTick = true;
    bShowMouseCursor = true;
    bEnableClickEvents = true;
    bEnableMouseOverEvents = true;
    // HUD draws one original pointer over the real hit boxes. Keep mouse event
    // handling enabled, while removing the separate operating-system cursor.
    DefaultMouseCursor = EMouseCursor::None;
    CurrentMouseCursor = EMouseCursor::None;
}

void ARoguePlayerController::BeginPlay()
{
    Super::BeginPlay();
    bSmokeDriverActive = FParse::Param(FCommandLine::Get(), TEXT("RogueSmoke"));
    FInputModeGameAndUI MenuInput;
    MenuInput.SetHideCursorDuringCapture(false);
    MenuInput.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    const bool bOffscreen=FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
    if(!bOffscreen)SetInputMode(MenuInput);
    // A playable launch should be visible on the player's desktop, even when
    // started by an editor helper. Offscreen validation must never show or
    // focus a native window, even if the engine creates a Slate viewport.
    if (!bOffscreen && GEngine && GEngine->GameViewport)
        if (const TSharedPtr<SWindow> Window=GEngine->GameViewport->GetWindow())
        {
            Window->ShowWindow();
            Window->BringToFront(true);
        }
}

FKey ARoguePlayerController::GetInteractKey()
{
    return FRogueInputBindings::GetKey(TEXT("Interact"));
}

void ARoguePlayerController::BeginBindingCapture(FName Action)
{
    if (!FRogueInputBindings::GetKey(Action).IsValid()) return;
    BindingCaptureAction = Action;
    BindingCaptureMessage = TEXT("Press a keyboard key. Escape cancels.");
    BindingCaptureStartFrame = GFrameCounter;
    BindingInputDrain = EKeys::Invalid;
    CaptureHeldKeys.Reset();
    TArray<FKey> Keys;
    EKeys::GetAllKeys(Keys);
    for (const FKey& Key : Keys) if (IsInputKeyDown(Key)) CaptureHeldKeys.Add(Key);
}

void ARoguePlayerController::CancelBindingCapture()
{
    BindingCaptureAction = NAME_None;
    BindingCaptureMessage = TEXT("Binding unchanged.");
    CaptureHeldKeys.Reset();
}

bool ARoguePlayerController::HandleBindingCapture()
{
    if (BindingInputDrain.IsValid())
    {
        // Consume both the binding press and its release before ordinary
        // navigation can see it. This also protects Escape cancellation.
        if (!IsInputKeyDown(BindingInputDrain)) BindingInputDrain = EKeys::Invalid;
        return true;
    }
    if (!IsBindingCaptureActive()) return false;
    if (GFrameCounter == BindingCaptureStartFrame) return true;
    CaptureHeldKeys.RemoveAll([&](const FKey& Key) { return !IsInputKeyDown(Key); });
    const bool bCancelKeyboard = WasInputKeyJustPressed(EKeys::Escape) && !CaptureHeldKeys.Contains(EKeys::Escape);
    const bool bCancelGamepad = WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right) && !CaptureHeldKeys.Contains(EKeys::Gamepad_FaceButton_Right);
    if (bCancelKeyboard || bCancelGamepad)
    {
        CancelBindingCapture();
        BindingInputDrain = bCancelGamepad ? EKeys::Gamepad_FaceButton_Right : EKeys::Escape;
        bLastInteractionDeviceGamepad = bCancelGamepad;
        return true;
    }
    TArray<FKey> Keys;
    EKeys::GetAllKeys(Keys);
    for (const FKey& Key : Keys)
    {
        if (Key.IsMouseButton() || Key.IsGamepadKey() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D()
            || Key == EKeys::AnyKey || CaptureHeldKeys.Contains(Key) || !WasInputKeyJustPressed(Key)) continue;
        bLastInteractionDeviceGamepad = false;
        FString Error;
        if (FRogueInputBindings::TrySetKey(BindingCaptureAction, Key, Error))
        {
            BindingCaptureMessage = FString::Printf(TEXT("Bound to %s."), *Key.GetDisplayName().ToString());
            BindingCaptureAction = NAME_None;
            CaptureHeldKeys.Reset();
            BindingInputDrain = Key;
        }
        else BindingCaptureMessage = Error + TEXT(" Escape cancels.");
        break;
    }
    return true;
}

void ARoguePlayerController::RefreshCursorConfinement()
{
    const URogueSettings* Preferences = GetGameInstance() ? GetGameInstance()->GetSubsystem<URogueSettings>() : nullptr;
    const bool bConfine = Preferences && Preferences->bConfineCursor;
    if (bConfine == bWasConfineCursor) return;
    bWasConfineCursor = bConfine;
    if (FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen"))) return;
    // Settings and the launch screen use GameAndUI; do not change gameplay's
    // mouse capture while its cursor is hidden.
    if (!bShowMouseCursor) return;
    FInputModeGameAndUI MenuInput;
    MenuInput.SetHideCursorDuringCapture(false);
    MenuInput.SetLockMouseToViewportBehavior(bConfine ? EMouseLockMode::LockAlways : EMouseLockMode::DoNotLock);
    SetInputMode(MenuInput);
}

void ARoguePlayerController::UpdateCursorInputMode(bool bInMenu, bool bNeedsCursor)
{
    if (bInMenu == bWasInMenu && bNeedsCursor == bWasCursorNeeded && bShowMouseCursor == bNeedsCursor) return;
    bShowMouseCursor = bNeedsCursor;
    if (!FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")))
    {
        if (bNeedsCursor)
        {
            FInputModeGameAndUI MenuInput;
            MenuInput.SetHideCursorDuringCapture(false);
            MenuInput.SetLockMouseToViewportBehavior(bWasConfineCursor ? EMouseLockMode::LockAlways : EMouseLockMode::DoNotLock);
            SetInputMode(MenuInput);
        }
        else
        {
            FInputModeGameOnly GameInput;
            GameInput.SetConsumeCaptureMouseDown(false);
            SetInputMode(GameInput);
        }
    }
    bWasInMenu = bInMenu;
    bWasCursorNeeded = bNeedsCursor;
}

bool ARoguePlayerController::IntersectAimPlane(const FVector& RayOrigin, const FVector& RayDirection, float PlaneZ, FVector& WorldPoint)
{
    if (RayOrigin.ContainsNaN() || RayDirection.ContainsNaN() || !FMath::IsFinite(PlaneZ) || FMath::Abs(RayDirection.Z) < KINDA_SMALL_NUMBER) return false;
    const double Distance = (PlaneZ - RayOrigin.Z) / RayDirection.Z;
    if (Distance < 0.0 || !FMath::IsFinite(Distance)) return false;
    WorldPoint = RayOrigin + RayDirection * Distance;
    WorldPoint.Z = PlaneZ;
    return !WorldPoint.ContainsNaN();
}

void ARoguePlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    ARogueGameMode* Game = GetWorld() ? GetWorld()->GetAuthGameMode<ARogueGameMode>() : nullptr;
    if (!Game) return;
    ARogueHUD* RogueHUD = Cast<ARogueHUD>(GetHUD());
    RefreshCursorConfinement();
    if (HandleBindingCapture())
    {
        if (Game->Hero) Game->Hero->SetMoveInput(FVector2D::ZeroVector);
        UpdateCursorInputMode(true, true);
        return;
    }
    const FVector2D GamepadMove(GetInputAnalogKeyState(EKeys::Gamepad_LeftX),-GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
    const FKey GamepadActivity[]={EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Down,EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder};
    for(const FKey& Key:GamepadActivity) if(WasInputKeyJustPressed(Key)) bLastInteractionDeviceGamepad=true;
    if(GamepadMove.SizeSquared()>.04f) bLastInteractionDeviceGamepad=true;
    const FKey KeyboardActivity[]={GetInteractKey(),EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::Up,EKeys::Down,EKeys::Left,EKeys::Right,EKeys::I,EKeys::T,EKeys::O,EKeys::Enter,EKeys::Escape,EKeys::Tab,EKeys::LeftMouseButton,EKeys::RightMouseButton};
    for(const FKey& Key:KeyboardActivity) if(WasInputKeyJustPressed(Key)) bLastInteractionDeviceGamepad=false;
    for(const auto& Binding:FRogueInputBindings::GetDefinitions())
        if(WasInputKeyJustPressed(FRogueInputBindings::GetKey(Binding.Action))) bLastInteractionDeviceGamepad=false;
    float MouseX,MouseY;
    if(GetMousePosition(MouseX,MouseY))
    {
        const FVector2D MousePosition(MouseX,MouseY);
        if(bHasInputMousePosition&&!MousePosition.Equals(LastInputMousePosition,.5f))bLastInteractionDeviceGamepad=false;
        LastInputMousePosition=MousePosition;bHasInputMousePosition=true;
    }
    if(RogueHUD)RogueHUD->HandlePointerFeedback();
    if (RogueHUD && RogueHUD->HandleLaunchInput(DeltaTime))
    {
        if (Game->Hero) Game->Hero->SetMoveInput(FVector2D::ZeroVector);
        UpdateCursorInputMode(true, true);
        return;
    }
    if (RogueHUD && RogueHUD->HandleSettingsInput())
    {
        if (Game->Hero) Game->Hero->SetMoveInput(FVector2D::ZeroVector);
        UpdateCursorInputMode(true, true);
        return;
    }
    if(Game->IsDescentPoolDeparturePending()||Game->GetDescentPoolFadeOpacity()>0.f)
    {
        if(Game->Hero)Game->Hero->SetMoveInput(FVector2D::ZeroVector);
        bShowMouseCursor=false;
        return;
    }
    const auto* Telemetry = GetGameInstance() ? GetGameInstance()->GetSubsystem<URogueTelemetrySubsystem>() : nullptr;
    if ((RogueHUD && RogueHUD->HandleStartupTelemetryInput()) || (Telemetry && Telemetry->IsStartupConsentPending()))
    {
        if (Game->Hero) Game->Hero->SetMoveInput(FVector2D::ZeroVector);
        UpdateCursorInputMode(true, true);
        return;
    }
    if(auto* Preview=GetWorld()->GetSubsystem<URogueArtPreviewSubsystem>())
    {Preview->HandleInput(this,DeltaTime);return;}
    // Tab closes ordinary overviews, even while an ALT definition is held.
    const bool bOverviewPressed = WasInputKeyJustPressed(EKeys::Tab) || WasInputKeyJustPressed(FRogueInputBindings::GetKey(TEXT("Overview")));
    if(Game->bRunOverviewOpen&&bOverviewPressed)
    {
        Game->ToggleRunOverview(); FRogueAudio::Play(this,TEXT("Menu")); return;
    }
    const bool bAltDown=IsInputKeyDown(EKeys::LeftAlt)||IsInputKeyDown(EKeys::RightAlt);
    const bool bFocused=!GEngine||!GEngine->GameViewport||!GEngine->GameViewport->Viewport||GEngine->GameViewport->Viewport->HasFocus();
    const bool bInspectConsumes=RogueHUD&&RogueHUD->UpdateKeywordInspection(bAltDown,bFocused);

    const bool bWalkingSanctuary = Game->Phase == ERoguePhase::Preparation && Game->bInSanctuary && !Game->bSanctuaryMenuOpen;
    const bool bInMenu = Game->bRunOverviewOpen || (Game->Phase != ERoguePhase::Playing && !bWalkingSanctuary);
    if (!bInspectConsumes && !bInMenu && WasInputKeyJustPressed(FRogueInputBindings::GetKey(TEXT("ManualAim")))) bManualAim = !bManualAim;
    const bool bNeedsCursor = bInMenu || bManualAim || (bAltDown&&bFocused);
    UpdateCursorInputMode(bInMenu, bNeedsCursor);

    if(RogueHUD&&RogueHUD->HandleEvolutionInput())return;
    if(RogueHUD&&RogueHUD->HandleDestinationInput())return;

    if (WasInputKeyJustPressed(EKeys::F8))
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/Rogue"), false, true, false, FIntRect(), true);
    }

    if(bInspectConsumes)
    {
        if(IsValid(Game->Hero))Game->Hero->SetMoveInput(FVector2D::ZeroVector);
        // Keep manual-aim mode and aim point while the cursor inspects UI.
        return;
    }
    ARogueHero* Hero = IsValid(Game->Hero) ? Game->Hero.Get() : Cast<ARogueHero>(GetPawn());
    URogueSettings* Preferences = GetGameInstance() ? GetGameInstance()->GetSubsystem<URogueSettings>() : nullptr;
    if (Preferences)
    {
        const bool bCanZoom = !bInMenu && (!Game->bInSanctuary || Game->bArtPreview);
        const bool bZoomIn = bCanZoom && (WasInputKeyJustPressed(EKeys::Add) || WasInputKeyJustPressed(EKeys::Equals)
            || WasInputKeyJustPressed(EKeys::MouseScrollUp));
        const bool bZoomOut = bCanZoom && (WasInputKeyJustPressed(EKeys::Subtract) || WasInputKeyJustPressed(EKeys::Hyphen)
            || WasInputKeyJustPressed(EKeys::MouseScrollDown));
        if (bZoomIn) Preferences->SetCameraWidth(Preferences->CameraWidth - 70.f);
        if (bZoomOut) Preferences->SetCameraWidth(Preferences->CameraWidth + 70.f);
        if (Hero && Hero->Camera) Hero->Camera->SetOrthoWidth(Game->bInSanctuary && !Game->bArtPreview ?
            RogueLobbyLayout::CameraWidth : RogueWorldProjection::CameraWidthFromPreference(Preferences->CameraWidth));
    }
    if (Hero && !bSmokeDriverActive)
    {
        FVector2D Move = FVector2D::ZeroVector;
        if (!bInMenu)
        {
            Move.X = (IsInputKeyDown(FRogueInputBindings::GetKey(TEXT("MoveRight"))) || IsInputKeyDown(EKeys::Right) ? 1.f : 0.f)
                   - (IsInputKeyDown(FRogueInputBindings::GetKey(TEXT("MoveLeft"))) || IsInputKeyDown(EKeys::Left) ? 1.f : 0.f);
            Move.Y = (IsInputKeyDown(FRogueInputBindings::GetKey(TEXT("MoveDown"))) || IsInputKeyDown(EKeys::Down) ? 1.f : 0.f)
                   - (IsInputKeyDown(FRogueInputBindings::GetKey(TEXT("MoveUp"))) || IsInputKeyDown(EKeys::Up) ? 1.f : 0.f);
            Move = Move.GetClampedToMaxSize(1.f);
            if(bWalkingSanctuary&&Move.IsNearlyZero()&&GamepadMove.SizeSquared()>.04f)
            {
                // Use the same screen-relative basis as keyboard navigation.
                // A radial dead zone preserves smooth analog lobby movement.
                const float Magnitude=FMath::Min(1.f,float(GamepadMove.Size()));
                Move=GamepadMove.GetSafeNormal()*FMath::Clamp((Magnitude-.2f)/.8f,0.f,1.f);
            }
        }
        const FVector WorldMove=RogueWorldProjection::ScreenMoveToWorld(Move);
        Hero->SetMoveInput(FVector2D(WorldMove.X,WorldMove.Y));
        if (!bInMenu)
        {
            FVector AimPoint = Hero->GetActorLocation() + Hero->GetAimDirection() * 100.f;
            FVector RayOrigin, RayDirection;
            if (bManualAim && DeprojectMousePositionToWorld(RayOrigin, RayDirection))
                IntersectAimPlane(RayOrigin, RayDirection, Hero->GetActorLocation().Z, AimPoint);
            Hero->SetManualAim(bManualAim, AimPoint);
        }
        if (!bInMenu && WasInputKeyJustPressed(FRogueInputBindings::GetKey(TEXT("Dodge")))) Hero->TryDodge();
    }

    if(RogueHUD&&RogueHUD->HandleCharacterMenuInput()) return;
    if(RogueHUD&&RogueHUD->HandleResultsInput()) return;
    if(RogueHUD&&RogueHUD->HandleQuestInput(DeltaTime)) return;
    if(RogueHUD&&RogueHUD->HandleDealerInput(DeltaTime)) return;
    if(RogueHUD&&RogueHUD->HandleGearInput(DeltaTime)) return;
    if(Game->bRunOverviewOpen)
    {
        if(WasInputKeyJustPressed(EKeys::Escape))
        {
            if(!RogueHUD||!RogueHUD->NavigateRunOverviewBack()) Game->ToggleRunOverview();
            FRogueAudio::Play(this,TEXT("Menu")); return;
        }
        if(RogueHUD) RogueHUD->HandleTalentInput(DeltaTime);
        return;
    }
    if(bOverviewPressed && (Game->Phase==ERoguePhase::Playing || Game->Phase==ERoguePhase::Paused || Game->Phase==ERoguePhase::ChoosingBoon || Game->Phase==ERoguePhase::Interacting))
    {
        if(RogueHUD) RogueHUD->ClosePauseSettings();
        Game->ToggleRunOverview(); FRogueAudio::Play(this,TEXT("Menu")); return;
    }
    if (RogueHUD) RogueHUD->HandleTalentInput(DeltaTime);
    if (Game->Phase == ERoguePhase::Interacting)
    {
        if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Tab))
        {
            Game->CancelWorldInteraction();
            FRogueAudio::Play(this, TEXT("Menu"));
            return;
        }
        if (RogueHUD) RogueHUD->HandleWorldChoiceInput();
        return;
    }
    if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Tab) ||
        (Game->Phase==ERoguePhase::Preparation&&Game->bSanctuaryMenuOpen&&WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)))
    {
        if(Game->Phase==ERoguePhase::ChoosingBoon&&Game->ActivePowerScrollId!=0&&WasInputKeyJustPressed(EKeys::Escape))
        {Game->CancelPowerScrollChoice();FRogueAudio::Play(this,TEXT("Menu"));return;}
        if (Game->Phase == ERoguePhase::Preparation && Game->bSanctuaryMenuOpen)
        {
            Game->CloseSanctuaryMenu();
            FRogueAudio::Play(this, TEXT("Menu"));
        }
        else if (Game->Phase == ERoguePhase::Paused && RogueHUD && RogueHUD->IsPauseSettingsOpen()) RogueHUD->ClosePauseSettings();
        else if (WasInputKeyJustPressed(EKeys::Escape) && (Game->Phase == ERoguePhase::Playing || Game->Phase == ERoguePhase::Paused))
        {
            Game->TogglePause();
            FRogueAudio::Play(this, TEXT("Menu"));
        }
    }
    if (WasInputKeyJustPressed(EKeys::Enter)||WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
    {
        if (Game->Phase == ERoguePhase::Preparation && Game->bSanctuaryMenuOpen && RogueHUD && RogueHUD->GetPreparationTab() == 0)
        {
            // All entry devices share the visible Start button's lock and
            // pending-forge checks, including a locked carousel preview.
            RogueHUD->NotifyHitBoxClick(TEXT("Start"));
        }
        else if (Game->Phase == ERoguePhase::Victory || Game->Phase == ERoguePhase::Defeat)
        {
            Game->ReturnToPreparation();
            FRogueAudio::Play(this, TEXT("Menu"));
        }
        else if (Game->Phase == ERoguePhase::Paused && (!RogueHUD || !RogueHUD->IsPauseSettingsOpen())) { Game->TogglePause(); FRogueAudio::Play(this, TEXT("Menu")); }
    }
    if (Game->Phase == ERoguePhase::ChoosingBoon)
    {
        if(RogueHUD) RogueHUD->HandleGiftInput();
    }

    if (Game->Phase == ERoguePhase::Preparation)
    {
        if ((WasInputKeyJustPressed(GetInteractKey())||WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)) && !Game->bSanctuaryMenuOpen) Game->InteractSanctuary();
        if (WasInputKeyJustPressed(FRogueInputBindings::GetKey(TEXT("Equipment")))) Game->OpenSanctuaryMenu(1);
        if (WasInputKeyJustPressed(FRogueInputBindings::GetKey(TEXT("Talents")))) Game->OpenSanctuaryMenu(2);
        if (WasInputKeyJustPressed(FRogueInputBindings::GetKey(TEXT("Settings")))) Game->OpenSanctuaryMenu(3);
    }
    else if (Game->Phase == ERoguePhase::Playing && (WasInputKeyJustPressed(GetInteractKey())||WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))) Game->InteractWorld();
}
