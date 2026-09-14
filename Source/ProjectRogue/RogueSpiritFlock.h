#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueSpiritFlock.generated.h"

class ARogueHero;
class UTexture2D;
class URogueArtSpriteComponent;

struct FRogueSpiritBirdSnapshot
{
    FVector Position=FVector::ZeroVector;
    FVector GroundPosition=FVector::ZeroVector;
    FVector RenderPosition=FVector::ZeroVector;
    FVector FlightDirection=FVector::ForwardVector;
    FQuat Rotation=FQuat::Identity;
    FVector2D Size=FVector2D::ZeroVector;
    FVector2D RenderSize=FVector2D::ZeroVector;
    FVector2D BodyPivotUV=FVector2D::ZeroVector;
    int32 Frame=0;
    int32 Variant=0;
    float FacingSign=1.f;
    float Opacity=0.f;
    bool bVisible=false;
};

/** Approved visual flock. Birds consume the real aura radius; they never deal damage. */
UCLASS()
class PROJECTROGUE_API ARogueSpiritFlock : public AActor
{
    GENERATED_BODY()
public:
    ARogueSpiritFlock();
    void Initialize(ARogueHero* InHero);
    void Reset();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void ApplyWorldOffset(const FVector& Offset,bool bWorldShift) override;
    bool HasImportedArt() const {return Sheet!=nullptr;}
    float GetRadius() const {return Radius;}
    float GetElapsedTime() const {return Elapsed;}
    int32 GetBirdCount() const {return Birds.Num();}
    int32 GetVisibleBirdCount() const;
    int32 GetRenderComponentCount() const {return Sprites.Num();}
    const TArray<FRogueSpiritBirdSnapshot>& GetBirds() const {return Birds;}
    static constexpr int32 MaximumBirds=10;
private:
    UPROPERTY(Transient) TWeakObjectPtr<ARogueHero> Hero;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> Sheet;
    UPROPERTY(Transient) TArray<TObjectPtr<URogueArtSpriteComponent>> Sprites;
    TArray<FRogueSpiritBirdSnapshot> Birds;
    float Radius=0.f;
    float Elapsed=0.f;
    void HideBirds();
    void FrameUV(int32 Variant,int32 Frame,FVector2D& UV,FVector2D& Size) const;
};
