#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RogueLightingSubsystem.generated.h"

class USceneComponent;
class UMaterialParameterCollection;
class UMaterialParameterCollectionInstance;

/** Bounded presentation-only lighting for painted sprites and ground. */
UCLASS()
class PROJECTROGUE_API URogueLightingSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    static constexpr int32 MaximumPersistentLights=8;
    static constexpr int32 MaximumPulses=4;
    static constexpr int32 MaximumLights=MaximumPersistentLights+MaximumPulses;
    static bool IsEnabled();
    static void AddLight(USceneComponent* Source,const FVector& LocalOffset,FLinearColor Color,float Radius,float Intensity,float Flicker=0.f);
    static void Pulse(const UObject* Context,FVector Position,FLinearColor Color,float Radius,float Intensity,float Duration=.3f,float Delay=0.f);
    static float Falloff(float Distance,float Radius);
    static float PulseEnvelope(float Age,float Duration);
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    int32 GetActiveLightCount() const { return ActiveLightCount; }
    int32 GetPulseCount() const { return Pulses.Num(); }
    int32 GetSourceCount() const { return Sources.Num(); }
    bool HasLightingMaterial() const { return Parameters!=nullptr; }
    void ClearPulses() { Pulses.Reset(); }
    void ShiftTransientLights(const FVector& Offset);
private:
    friend class FRogueLightingLifecycleTest;
    struct FSource
    {
        TWeakObjectPtr<USceneComponent> Component;
        FVector Offset=FVector::ZeroVector;
        FLinearColor Color=FLinearColor::White;
        float Radius=300,Intensity=.5f,Flicker=0,Phase=0;
    };
    struct FPulse
    {
        FVector Position=FVector::ZeroVector;
        FLinearColor Color=FLinearColor::White;
        float Radius=200,Intensity=.5f,Age=0,Duration=.3f;
    };
    UPROPERTY(Transient) TObjectPtr<UMaterialParameterCollection> Collection;
    UPROPERTY(Transient) TObjectPtr<UMaterialParameterCollectionInstance> Parameters;
    TArray<FSource> Sources;
    TArray<FPulse> Pulses;
    float Clock=0.f;
    int32 ActiveLightCount=0;
    FDelegateHandle RebaseHandle;
    void OnRebase(UWorld* World,FIntVector Previous,FIntVector Current);
};
