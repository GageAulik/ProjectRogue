#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RoguePlayerController.generated.h"

/** Polls a compact keyboard layout without requiring editor-created input assets. */
UCLASS()
class PROJECTROGUE_API ARoguePlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    ARoguePlayerController();
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaTime) override;
    static FKey GetInteractKey();
    FString GetInteractionGlyph() const { return bLastInteractionDeviceGamepad?TEXT("A"):GetInteractKey().GetDisplayName().ToString(); }
    bool IsUsingGamepad() const { return bLastInteractionDeviceGamepad; }
    void BeginBindingCapture(FName Action);
    void CancelBindingCapture();
    bool IsBindingCaptureActive() const { return !BindingCaptureAction.IsNone(); }
    FName GetBindingCaptureAction() const { return BindingCaptureAction; }
    const FString& GetBindingCaptureMessage() const { return BindingCaptureMessage; }
    bool IsManualAimEnabled() const { return bManualAim; }
    void SetManualAimEnabled(bool bEnabled) { bManualAim = bEnabled; }
    static bool IntersectAimPlane(const FVector& RayOrigin, const FVector& RayDirection, float PlaneZ, FVector& WorldPoint);

private:
    bool HandleBindingCapture();
    void RefreshCursorConfinement();
    void UpdateCursorInputMode(bool bInMenu, bool bNeedsCursor);
    FName BindingCaptureAction;
    FString BindingCaptureMessage;
    TArray<FKey> CaptureHeldKeys;
    FKey BindingInputDrain;
    uint64 BindingCaptureStartFrame = 0;
    bool bWasConfineCursor = false;
    FVector2D LastInputMousePosition = FVector2D::ZeroVector;
    bool bHasInputMousePosition = false;
    bool bWasInMenu = true;
    bool bManualAim = false;
    bool bWasCursorNeeded = true;
    bool bSmokeDriverActive = false;
    bool bLastInteractionDeviceGamepad = false;
};
