#pragma once

#include "CoreMinimal.h"
#include "RogueTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RogueSettings.generated.h"

UENUM(BlueprintType)
enum class ERogueSettingsCategory : uint8 { Gameplay, LootFilter, Accessibility, Graphics, Audio, Text, Display, Controls };

/** Local audio and viewing preferences, independent of character progression. */
UCLASS()
class PROJECTROGUE_API URogueSettings : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    UPROPERTY(BlueprintReadOnly) float CameraWidth = 1030.f;
    UPROPERTY(BlueprintReadOnly) float InterfaceScale = 1.f;
    UPROPERTY(BlueprintReadOnly) float CombatEffectsScale = .45f;
    UPROPERTY(BlueprintReadOnly) float CameraShakeScale = .35f;
    UPROPERTY(BlueprintReadOnly) float MasterVolume = 1.f;
    UPROPERTY(BlueprintReadOnly) float SoundEffectsVolume = 1.f;
    UPROPERTY(BlueprintReadOnly) bool bShowDamageNumbers = true;
    UPROPERTY(BlueprintReadOnly) bool bShowCriticalNumbers = true;
    UPROPERTY(BlueprintReadOnly) bool bShowHealingNumbers = true;
    UPROPERTY(BlueprintReadOnly) float CursorScale = 1.f;
    UPROPERTY(BlueprintReadOnly) bool bHighlightCursor = false;
    UPROPERTY(BlueprintReadOnly) bool bConfineCursor = false;
    UFUNCTION(BlueprintCallable) void SetCameraWidth(float Value);
    UFUNCTION(BlueprintCallable) void SetInterfaceScale(float Value);
    UFUNCTION(BlueprintCallable) void SetCombatEffectsScale(float Value);
    UFUNCTION(BlueprintCallable) void SetCameraShakeScale(float Value);
    UFUNCTION(BlueprintCallable) void SetMasterVolume(float Value);
    UFUNCTION(BlueprintCallable) void SetSoundEffectsVolume(float Value);
    UFUNCTION(BlueprintCallable) void SetShowDamageNumbers(bool bShow);
    UFUNCTION(BlueprintCallable) void SetShowCriticalNumbers(bool bShow);
    UFUNCTION(BlueprintCallable) void SetShowHealingNumbers(bool bShow);
    UFUNCTION(BlueprintCallable) void SetCursorScale(float Value);
    UFUNCTION(BlueprintCallable) void SetHighlightCursor(bool bEnabled);
    UFUNCTION(BlueprintCallable) void SetConfineCursor(bool bEnabled);
    UFUNCTION(BlueprintPure) bool ShouldShowGroundItemLabel(ERogueRarity Rarity) const;
    UFUNCTION(BlueprintCallable) void SetShowGroundItemLabel(ERogueRarity Rarity, bool bShow);
    UFUNCTION(BlueprintPure) float GetEffectsGain() const { return MasterVolume * SoundEffectsVolume; }
    /** Restores only this category; reporting consent is held by a separate subsystem. */
    UFUNCTION(BlueprintCallable) void RestoreCategoryDefaults(ERogueSettingsCategory Category);
    UFUNCTION(BlueprintCallable) void RestoreDefaults();
private:
    friend class URogueCrossroadsAudit;
    friend class URogueQuestMasteryAudit;
    friend class URogueQuestBoardAudit;
    friend class URogueUnifiedUIAuditSubsystem;
    friend class URoguePowerMotionAudit;
    friend class URogueAscensionAudit;
    friend class URogueFormationAudit;
    friend class URogueWaterAudit;
    friend class URogueWardenAudit;
    friend class URogueLightingValidationSubsystem;
    friend class URogueCombatWavesAuditSubsystem;
    friend class FRogueAudioPreferencesTest;
    friend class FRogueCombatTextPreferencesTest;
    friend class FRogueRoadPresentationTest;
    friend class FRogueExpandedPreferencesTest;
    // Keep individual config keys rather than enum ordinals as persisted identities.
    bool GroundItemLabels[5] = { true, true, true, true, true };
    bool bPersistent = false;
    FString PreferencesPath;
    void Load();
    void Save();
};
