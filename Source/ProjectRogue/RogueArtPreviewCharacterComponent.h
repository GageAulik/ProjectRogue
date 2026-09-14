#pragma once
#include "CoreMinimal.h"
#include "RogueArtSpriteComponent.h"
#include "RogueAnimationProfile.h"
#include "RogueSpriteComponent.h"
#include "RogueArtPreviewCharacterComponent.generated.h"

/** Isolated painted study. The hidden production sprite remains the combat clock. */
UCLASS()
class PROJECTROGUE_API URogueArtPreviewCharacterComponent : public URogueArtSpriteComponent
{
    GENERATED_BODY()
public:
    URogueArtPreviewCharacterComponent();
    /** Keiana or Hoplite; requires -RogueArtPreview and imported study profile. */
    static URogueArtPreviewCharacterComponent* Attach(AActor* Owner,URogueSpriteComponent* TimingSprite,FName StudyId);
    virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
    virtual void ApplyWorldOffset(const FVector& Offset,bool bWorldShift) override;
    virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
    void UpdatePresentation(float DeltaTime);
    int32 GetStudyFrame() const {return StudyFrame;}
    float GetScreenFacing() const {return ScreenFacing;}
    bool HasMeasuredStudy() const {return StudyProfile&&StudyProfile->FrameLayouts.Num()==16;}
    URogueSpriteComponent* GetTimingSprite() const {return TimingSprite.Get();}
    /** Exact foot anchor and camera-facing plane, independent of gameplay coordinates. */
    static FTransform FrameTransform(const FRogueAnimationFrame& Frame,const FVector& Foot,const FRotator& CameraRotation,
        float Facing,float AtlasWorldWidth,float AtlasWorldHeight);
    static int32 MapStudyFrame(ERogueAnimationState State,int32 SourceLocalFrame,int32 SourceFrameCount);
private:
    UPROPERTY(Transient) TObjectPtr<URogueAnimationProfile> StudyProfile;
    UPROPERTY(Transient) TObjectPtr<URogueArtSpriteComponent> ContactShadow;
    TWeakObjectPtr<URogueSpriteComponent> TimingSprite;
    FVector PreviousPosition=FVector::ZeroVector,WorldFacing=FVector::ForwardVector;
    ERogueAnimationState PreviousState=ERogueAnimationState::Idle;
    FName StudyId;
    float AtlasWidth=640.f,AtlasHeight=640.f,ScreenFacing=1.f,OppositeTime=0.f;
    int32 StudyFrame=INDEX_NONE,PreviousLocalFrame=INDEX_NONE;
    bool bOriginalVisible=true;
};
