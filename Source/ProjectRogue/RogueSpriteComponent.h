#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "RogueAnimationProfile.h"
#include "RogueSpriteComponent.generated.h"

class UMaterialInstanceDynamic;
class UTexture2D;

/** A crisp, unlit billboard using an atlas cell; gameplay never depends on its geometry. */
UCLASS(ClassGroup=(Rogue), meta=(BlueprintSpawnableComponent))
class PROJECTROGUE_API URogueSpriteComponent : public UStaticMeshComponent
{
    GENERATED_BODY()
public:
    URogueSpriteComponent();
    virtual void OnRegister() override;
    virtual void OnUnregister() override;
    virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    UFUNCTION(BlueprintCallable) void SetSprite(FName Name, float Width=100.f, float Height=100.f);
    UFUNCTION(BlueprintCallable) void SetTint(FLinearColor Color);
    UFUNCTION(BlueprintCallable) bool SetAnimationProfile(FName Id);
    UFUNCTION(BlueprintCallable) void PlayAnimation(ERogueAnimationState State, bool bRestart = false, float DurationOverride = 0.f);
    void SetFacing(float DirectionX);
    void SetWorldFacing(const FVector& WorldDirection);
    void AdvanceAnimation(float DeltaTime);
    bool IsAnimationFinished() const;
    float GetAnimationDuration(ERogueAnimationState State) const;
    float GetAttackReleaseTime(float DurationOverride) const;
    int32 GetFrameIndex() const;
    ERogueAnimationState GetAnimationState() const { return AnimationState; }
    URogueAnimationProfile* GetAnimationProfile() const { return AnimationProfile; }
    float GetSpriteWidth() const { return SpriteWidth; }
    float GetSpriteHeight() const { return SpriteHeight; }
    /** Render-only height; the gameplay owner and its ground shadow never bob. */
    float GetVisualElevation() const;
    float GetContactShadowOpacity() const;
    bool IsActorBodySprite() const;
    static bool GetAtlasUV(FName Name, FVector2D& UVMin, FVector2D& UVMax);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprite") FName SpriteName = TEXT("Hero");
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprite") FLinearColor SpriteTint = FLinearColor::White;
private:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SpriteMaterial;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> VisualTexture;
    UPROPERTY(Transient) TObjectPtr<URogueAnimationProfile> AnimationProfile;
    FName AnimationProfileId;
    ERogueAnimationState AnimationState = ERogueAnimationState::Idle;
    float AnimationTime = 0.f;
    float AnimationDurationOverride = 0.f;
    int32 LastFrame = INDEX_NONE;
    FVector PreviousOwnerPosition=FVector::ZeroVector;
    float SpriteWidth=100.f;
    float SpriteHeight=100.f;
    float Facing=1.f;
    bool bLocomotionMoving=false;
    float LocomotionStopTime=0.f;
    float OppositeFacingTime=0.f;
    float HoverTime=0.f;
    float AppliedVisualElevation=0.f;
    bool IsCharacterSprite() const;
    void UpdateLocomotion(const FVector& Movement,float DeltaTime);
    void ApplyVisual();
    void ApplyAnimationFrame();
    void ApplyFrameTransform();
    void UpdateGroundSorting();
    UTexture2D* MakeGlyph(FName Name);
    friend class FRogueSpriteLocomotionTest;
};
