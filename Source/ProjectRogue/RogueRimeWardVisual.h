#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueRimeWardVisual.generated.h"

class ARogueGameMode;
class ARogueHero;
class URogueDivinity;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

struct FRogueRimeWardPresentation
{
    bool bBubbleVisible=false;
    bool bForming=false;
    int32 Formations=0;
    int32 Shatters=0;
    int32 VisibleFragments=0;
    float DetailStrength=0.f;
    float RotationRadians=0.f;
    FVector Center=FVector::ZeroVector;
};

/** Presentation only. The divinity's actual single-hit ward owns all protection. */
UCLASS()
class PROJECTROGUE_API ARogueRimeWardVisual : public AActor
{
    GENERATED_BODY()
public:
    ARogueRimeWardVisual();
    void Initialize(ARogueGameMode* InMode,URogueDivinity* InDivinity,ARogueHero* InHero);
    void Synchronize();
    // Called only by the successful damage-absorption path, never by visual expiry.
    void NotifyAbsorbed();
    void Clear();
    virtual void Tick(float DeltaSeconds) override;
    virtual void ApplyWorldOffset(const FVector& Offset,bool bWorldShift) override;
    FRogueRimeWardPresentation GetPresentation() const;
private:
    friend class FRogueRimeWardVisualTest;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Bubble;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Fragments;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BubbleMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FragmentMaterial;
    UPROPERTY(Transient) TWeakObjectPtr<ARogueGameMode> Mode;
    UPROPERTY(Transient) TWeakObjectPtr<ARogueHero> Hero;
    UPROPERTY(Transient) TWeakObjectPtr<URogueDivinity> Divinity;
    FVector ShatterOrigin=FVector::ZeroVector;
    float ReadyAge=0.f,IdleAge=0.f,ShatterAge=1.f,DetailStrength=0.f;
    float Width=110.f,Height=128.f;
    int32 Formations=0,Shatters=0;
    bool bReady=false;
    bool HasLiveOwner() const;
    FVector BubbleCenter() const;
    void UpdateVisuals();
};
