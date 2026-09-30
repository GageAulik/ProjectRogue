#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RogueDunesBolt.generated.h"

class ARogueEnemy;
class URogueArtSpriteComponent;
class URogueSpriteComponent;

/** Captured curved projectile. Preview and swept collision use the same polyline. */
UCLASS(Transient, NotPlaceable)
class PROJECTROGUE_API ARogueDunesBolt : public AActor
{
    GENERATED_BODY()
public:
    ARogueDunesBolt();
    static constexpr float Speed=300.f;
    static constexpr float Duration=2.4f;
    static constexpr float Radius=14.f;
    static constexpr int32 Segments=6;
    static FVector CurvePoint(FVector Origin,FVector Aim,float Bend,float Time);
    static ARogueDunesBolt* Spawn(ARogueEnemy* Owner,FVector Origin,FVector Aim,float Bend,float Damage,FName Source);
    virtual void Tick(float DeltaSeconds) override;
    virtual void ApplyWorldOffset(const FVector& Offset,bool bWorldShift) override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<URogueArtSpriteComponent> Art;
private:
    friend class FRogueProjectilePersistenceTest;
    UPROPERTY(Transient) TObjectPtr<URogueSpriteComponent> SpearArt;
    FVector Start=FVector::ZeroVector,Direction=FVector::ForwardVector;
    float Curvature=0.f,Age=0.f,Damage=0.f;
    FName SourceId;
    void UpdateVisual(FVector Travel);
};
