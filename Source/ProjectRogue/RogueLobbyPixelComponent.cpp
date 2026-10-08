#include "RogueLobbyPixelComponent.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueLaunchFlow.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
TAutoConsoleVariable<int32> LobbyPixelMode(TEXT("r.Rogue.LobbyPixelMode"), 0,
    TEXT("Lobby world treatment: 0 untreated (default), 1 subtle, 2 coarse. UI and expeditions remain unchanged."), ECVF_Default);
}

URogueLobbyPixelComponent::URogueLobbyPixelComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void URogueLobbyPixelComponent::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Hero = Cast<ARogueHero>(GetOwner())) Camera = Hero->Camera;
    // Prewarm the optional asset while the opening masks the world. The shader
    // only enters the camera's blendables after the real lobby is available.
    PixelMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Lobby/M_LobbyPixels.M_LobbyPixels"));
    if (PixelMaterial) PixelInstance = UMaterialInstanceDynamic::Create(PixelMaterial, this);
    else UE_LOG(LogTemp, Warning, TEXT("Lobby pixel comparison material is unavailable; using untreated world artwork."));
    FString Treatment;
    if (FParse::Value(FCommandLine::Get(), TEXT("RogueLobbyPixel="), Treatment))
    {
        if (Treatment.Equals(TEXT("Subtle"), ESearchCase::IgnoreCase)) ReviewOverride = ERogueLobbyPixelTreatment::Subtle;
        else if (Treatment.Equals(TEXT("Coarse"), ESearchCase::IgnoreCase)) ReviewOverride = ERogueLobbyPixelTreatment::Coarse;
        else ReviewOverride = ERogueLobbyPixelTreatment::Untreated;
    }
    RefreshPresentation();
}

void URogueLobbyPixelComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Camera && PixelInstance) Camera->PostProcessSettings.RemoveBlendable(PixelInstance);
    bApplied = false;
    Super::EndPlay(Reason);
}

void URogueLobbyPixelComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    RefreshPresentation();
}

ERogueLobbyPixelTreatment URogueLobbyPixelComponent::GetTreatment() const
{
    if (ReviewOverride.IsSet()) return ReviewOverride.GetValue();
    const int32 Mode = LobbyPixelMode.GetValueOnGameThread();
    return Mode == 1 ? ERogueLobbyPixelTreatment::Subtle : Mode == 2 ? ERogueLobbyPixelTreatment::Coarse : ERogueLobbyPixelTreatment::Untreated;
}

void URogueLobbyPixelComponent::SetTreatment(ERogueLobbyPixelTreatment Treatment)
{
    ReviewOverride = Treatment;
    RefreshPresentation();
}

void URogueLobbyPixelComponent::ClearTreatmentOverride()
{
    ReviewOverride.Reset();
    RefreshPresentation();
}

void URogueLobbyPixelComponent::RefreshPresentation()
{
    if (!Camera) return;
    const auto* World = GetWorld();
    const auto* Game = World ? World->GetAuthGameMode<ARogueGameMode>() : nullptr;
    const auto* Instance = World ? World->GetGameInstance() : nullptr;
    const auto* Opening = Instance ? Instance->GetSubsystem<URogueLaunchSubsystem>() : nullptr;
    auto* Controller = Cast<APlayerController>(Cast<APawn>(GetOwner()) ? Cast<APawn>(GetOwner())->GetController() : nullptr);
    FIntPoint Viewport = FIntPoint::ZeroValue;
    if (Controller) Controller->GetViewportSize(Viewport.X, Viewport.Y);
    CurrentGrid = RogueLobbyPixel::Grid(Viewport, GetTreatment(), Camera->OrthoWidth);
    const bool bWanted = PixelInstance && Game && RogueLobbyPixel::ShouldApply(GetTreatment(),
        Game->Phase == ERoguePhase::Preparation, Game->bInSanctuary, Game->bArtPreview,
        Opening && Opening->GetState().BlocksLobbyInput(), Viewport);
    if (PixelInstance && (Viewport != LastViewport || CurrentGrid.CellPixels != LastCell))
    {
        PixelInstance->SetVectorParameterValue(TEXT("ViewportPixels"), FLinearColor(Viewport.X, Viewport.Y, 0.f, 0.f));
        PixelInstance->SetScalarParameterValue(TEXT("CellPixels"), CurrentGrid.CellPixels);
        LastViewport = Viewport;
        LastCell = CurrentGrid.CellPixels;
    }
    if (bWanted != bApplied)
    {
        if (bWanted) Camera->PostProcessSettings.AddBlendable(PixelInstance, 1.f);
        else Camera->PostProcessSettings.RemoveBlendable(PixelInstance);
        bApplied = bWanted;
    }
}
