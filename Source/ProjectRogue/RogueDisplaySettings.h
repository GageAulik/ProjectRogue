#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "RogueDisplaySettings.generated.h"

UENUM(BlueprintType)
enum class ERogueWindowMode : uint8 { Fullscreen, Borderless, Windowed };

/** Video preferences use the engine's existing persisted keys. */
struct PROJECTROGUE_API FRogueDisplayPreferences
{
    FIntPoint Resolution = FIntPoint(1600,900);
    ERogueWindowMode WindowMode = ERogueWindowMode::Windowed;
    bool bVSync = false;
    bool operator==(const FRogueDisplayPreferences& Other) const
    { return Resolution==Other.Resolution && WindowMode==Other.WindowMode && bVSync==Other.bVSync; }
    bool operator!=(const FRogueDisplayPreferences& Other) const { return !(*this==Other); }
    bool IsValid() const;
};

/** Pure confirmation state, also exercised without changing a test machine's display. */
struct PROJECTROGUE_API FRogueDisplayConfirmation
{
    static constexpr double DurationSeconds = 15.;
    FRogueDisplayPreferences Previous, Proposed;
    bool bPending = false;
    double Deadline = 0.;
    bool Begin(const FRogueDisplayPreferences& Current,const FRogueDisplayPreferences& Next,double Now);
    bool HasExpired(double Now) const;
    bool Keep(double Now);
    bool Revert(FRogueDisplayPreferences& Out);
    float SecondsRemaining(double Now) const;
};

/** A recovery record survives engine window-position saves and interrupted previews. */
namespace RogueDisplayRecovery
{
    PROJECTROGUE_API bool Save(const FString& Path,const FRogueDisplayPreferences& Previous);
    PROJECTROGUE_API bool Load(const FString& Path,FRogueDisplayPreferences& Previous);
    PROJECTROGUE_API void Clear(const FString& Path);
}

/** Resolution changes remain temporary until accepted. Timeout also runs while paused. */
UCLASS()
class PROJECTROGUE_API URogueDisplaySettings : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return !IsTemplate() && bInitialized && Confirmation.bPending; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;
    virtual UWorld* GetTickableGameObjectWorld() const override;

    FRogueDisplayPreferences GetCurrent() const;
    FRogueDisplayPreferences GetDefaults() const;
    TArray<FIntPoint> GetSupportedResolutions() const;
    bool CanChangeDisplay() const;
    bool ApplyPreview(const FRogueDisplayPreferences& Preferences);
    bool RestoreDefaultsPreview() { return ApplyPreview(GetDefaults()); }
    bool KeepPreview();
    void RevertPreview();
    bool IsPreviewPending() const { return Confirmation.bPending; }
    float GetPreviewSecondsRemaining() const;
    const FString& GetLastErrorText() const { return LastError; }
private:
    bool bInitialized = false;
    FRogueDisplayConfirmation Confirmation;
    FString LastError;
    void ApplyWithoutSaving(const FRogueDisplayPreferences& Preferences);
};
