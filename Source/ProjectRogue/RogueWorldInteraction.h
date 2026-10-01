#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueWorldInteraction.generated.h"

class URogueSpriteComponent;
class URogueArtSpriteComponent;
class URogueGroundComponent;

/** A validated world focus; input and nearby HUD presentation consume the same target. */
struct PROJECTROGUE_API FRogueInteractionPrompt
{
    FName TargetId;
    FString ObjectName;
    FString Action;
    FVector WorldPosition = FVector::ZeroVector;
    FVector WorldAnchor = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct PROJECTROGUE_API FRogueWorldChoice
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 ChoiceId = 0;
    UPROPERTY(BlueprintReadOnly) FString Title;
    UPROPERTY(BlueprintReadOnly) FString Description;
    UPROPERTY(BlueprintReadOnly) FString CostText;
    UPROPERTY(BlueprintReadOnly) FString DurationText;
    UPROPERTY(BlueprintReadOnly) int32 SchoolIndex = -1;
    UPROPERTY(BlueprintReadOnly) bool bAvailable = true;
};

UENUM(BlueprintType)
enum class ERogueWorldSite : uint8 { Treasure, Shrine, CursedAltar, TempleTrial, SurvivalTrial, BurialTrial, RelicGuardian, FruitTree, AmbrosialSpring,
    DuneTreasury, DuneObelisk, DuneVault, DuneOracle, MemorialBrazier, FuneraryAlcove, CausewayGuardian };

/** A streamed presentation of a site. Its consumed state lives in the expedition ledger. */
UCLASS()
class PROJECTROGUE_API ARogueWorldInteractable : public AActor
{
    GENERATED_BODY()
public:
    ARogueWorldInteractable();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueSpriteComponent> Sprite;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> Halo;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> Art;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> Flame;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueGroundComponent> GroundShadow;
    FIntPoint SiteId = FIntPoint::ZeroValue;
    ERogueWorldSite Kind = ERogueWorldSite::Treasure;
    bool bConsumed = false;
    static constexpr float InteractionRadius = 220.f;
    void Initialize(FIntPoint Id, ERogueWorldSite InKind, bool bUsed);
    void SetConsumed();
    void SetOutcome(bool bCompleted);
    FString GetSiteName() const;
    FString GetInteractionAction() const;
    FVector GetPromptAnchor() const;
    void SetInteractionFocused(bool bInFocused) { bInteractionFocused=bInFocused; }
    bool IsInteractionFocused() const { return bInteractionFocused && !bConsumed; }
    // Body visibility depends on an actual loaded texture and material, never on
    // whether the site was visited/used. Safe to refresh after streamed reconstruction.
    void RefreshPresentationVisibility();
    bool IsUsingImportedBody() const;
    bool HasVisibleBody() const;
    FString GetVisualDiagnostic() const;
private:
    void UpdateGroundSorting();
    void UpdateShadow();
    void UpdateLocalLight();
    FVector2D ShadowUVMin=FVector2D::ZeroVector,ShadowUVSize=FVector2D(1,1),ShadowAnchor=FVector2D(.5,1),ShadowArtSize=FVector2D::ZeroVector;
    FLinearColor LocalLightColor=FLinearColor::White;
    float LocalLightRadius=0.f;
    bool bShadowLightingEnabled=false;
    bool bInteractionFocused=false;
    FLinearColor PropColor=FLinearColor::White,EffectColor=FLinearColor::White,HaloColor=FLinearColor::White;
    float VisualTime=0.f,FeedbackRemaining=0.f;
    bool bCompletedOutcome=false;
    bool bHasHaloMaterial=false;
};
