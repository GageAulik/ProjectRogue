#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RogueLobbyPixel.h"
#include "RogueLobbyPixelComponent.generated.h"

class UCameraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** One optional camera-local post-tonemap pass; Canvas and Slate render afterwards. */
UCLASS()
class PROJECTROGUE_API URogueLobbyPixelComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    URogueLobbyPixelComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    void RefreshPresentation();
    // A transient review override. It never writes settings or progression.
    void SetTreatment(ERogueLobbyPixelTreatment Treatment);
    void ClearTreatmentOverride();
    ERogueLobbyPixelTreatment GetTreatment() const;
    bool IsEffectApplied() const { return bApplied; }
    bool HasMaterial() const { return PixelMaterial != nullptr; }
    FRogueLobbyPixelGrid GetGrid() const { return CurrentGrid; }
    const UMaterialInterface* GetBaseMaterial() const { return PixelMaterial; }
private:
    UPROPERTY() TObjectPtr<UMaterialInterface> PixelMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PixelInstance;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    FRogueLobbyPixelGrid CurrentGrid;
    TOptional<ERogueLobbyPixelTreatment> ReviewOverride;
    bool bApplied = false;
    FIntPoint LastViewport = FIntPoint::ZeroValue;
    int32 LastCell = 0;
};
