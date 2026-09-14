#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueActorShadowSubsystem.generated.h"

class URogueSpriteComponent;
class UInstancedStaticMeshComponent;

struct FRogueActorShadow
{
    FVector Ground=FVector::ZeroVector;
    FVector2D Size=FVector2D::ZeroVector;
    float Opacity=0.f;
};

/** One bounded instanced draw family for the living cast, independent of sprite poses. */
UCLASS()
class PROJECTROGUE_API URogueActorShadowSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    static constexpr int32 MaximumVisibleShadows=512;
    static bool LightingEnabled();
    static bool Describe(const URogueSpriteComponent* Sprite,FRogueActorShadow& Out);
    void RegisterSprite(URogueSpriteComponent* Sprite);
    void UnregisterSprite(URogueSpriteComponent* Sprite);
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    int32 GetRegisteredCount() const { return Registered.Num(); }
    int32 GetVisibleCount() const { return VisibleCount; }
    const UInstancedStaticMeshComponent* GetRenderer() const { return Instances; }
private:
    TArray<TWeakObjectPtr<URogueSpriteComponent>> Registered;
    UPROPERTY(Transient) TObjectPtr<AActor> RenderOwner;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Instances;
    int32 VisibleCount=0;
    bool EnsureRenderer();
};
