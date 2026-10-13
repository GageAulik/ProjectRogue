#include "RogueSettings.h"
#include "RogueAudio.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

namespace RoguePreferences
{
    const TCHAR* Section = TEXT("ProjectRogue.ViewingPreferences");
    const TCHAR* GroundLabelKeys[] = { TEXT("ShowCommonGroundLabels"), TEXT("ShowMagicGroundLabels"),
        TEXT("ShowRareGroundLabels"), TEXT("ShowUniqueGroundLabels"), TEXT("ShowLegendaryGroundLabels") };
}

void URogueSettings::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    const FString CommandLine(FCommandLine::Get());
    bPersistent = !IsRunningCommandlet() && !FApp::IsUnattended()
        && !FParse::Param(FCommandLine::Get(), TEXT("RogueArtPreview"))
        && !FParse::Param(FCommandLine::Get(), TEXT("RogueArtPreviewAudit"))
        && !FParse::Param(FCommandLine::Get(), TEXT("RogueEnvironmentAudit"))
        && !FParse::Param(FCommandLine::Get(), TEXT("RogueSanctuaryAudit"))
        && !FParse::Param(FCommandLine::Get(), TEXT("RogueDunesVisualAudit"))
        && !FParse::Param(FCommandLine::Get(), TEXT("RogueDunesLateAudit"))
        && !CommandLine.Contains(TEXT("Automation"), ESearchCase::IgnoreCase)
        && !CommandLine.Contains(TEXT("RogueSmoke"), ESearchCase::IgnoreCase);
    PreferencesPath = GGameUserSettingsIni;
    Load();
}

void URogueSettings::Load()
{
    if (bPersistent && GConfig && !PreferencesPath.IsEmpty())
    {
        GConfig->GetFloat(RoguePreferences::Section, TEXT("CameraWidth"), CameraWidth, PreferencesPath);
        GConfig->GetFloat(RoguePreferences::Section, TEXT("InterfaceScale"), InterfaceScale, PreferencesPath);
        GConfig->GetFloat(RoguePreferences::Section, TEXT("CombatEffectsScale"), CombatEffectsScale, PreferencesPath);
        GConfig->GetFloat(RoguePreferences::Section, TEXT("CameraShakeScale"), CameraShakeScale, PreferencesPath);
        GConfig->GetFloat(RoguePreferences::Section, TEXT("MasterVolume"), MasterVolume, PreferencesPath);
        GConfig->GetFloat(RoguePreferences::Section, TEXT("SoundEffectsVolume"), SoundEffectsVolume, PreferencesPath);
        GConfig->GetBool(RoguePreferences::Section,TEXT("ShowDamageNumbers"),bShowDamageNumbers,PreferencesPath);
        GConfig->GetBool(RoguePreferences::Section,TEXT("ShowCriticalNumbers"),bShowCriticalNumbers,PreferencesPath);
        GConfig->GetBool(RoguePreferences::Section,TEXT("ShowHealingNumbers"),bShowHealingNumbers,PreferencesPath);
        GConfig->GetFloat(RoguePreferences::Section,TEXT("CursorScale"),CursorScale,PreferencesPath);
        GConfig->GetBool(RoguePreferences::Section,TEXT("HighlightCursor"),bHighlightCursor,PreferencesPath);
        GConfig->GetBool(RoguePreferences::Section,TEXT("ConfineCursor"),bConfineCursor,PreferencesPath);
        for (int32 Index=0;Index<UE_ARRAY_COUNT(GroundItemLabels);++Index)
            GConfig->GetBool(RoguePreferences::Section,RoguePreferences::GroundLabelKeys[Index],GroundItemLabels[Index],PreferencesPath);
    }
    CameraWidth = FMath::IsFinite(CameraWidth) ? FMath::Clamp(CameraWidth, 760.f, 1500.f) : 1030.f;
    InterfaceScale = FMath::IsFinite(InterfaceScale) ? FMath::Clamp(InterfaceScale, 1.f, 1.35f) : 1.f;
    CombatEffectsScale = FMath::IsFinite(CombatEffectsScale) ? FMath::Clamp(CombatEffectsScale, 0.f, 1.f) : .45f;
    CameraShakeScale = FMath::IsFinite(CameraShakeScale) ? FMath::Clamp(CameraShakeScale, 0.f, 1.f) : .35f;
    MasterVolume = FMath::IsFinite(MasterVolume) ? FMath::Clamp(MasterVolume, 0.f, 1.f) : 1.f;
    SoundEffectsVolume = FMath::IsFinite(SoundEffectsVolume) ? FMath::Clamp(SoundEffectsVolume, 0.f, 1.f) : 1.f;
    CursorScale = FMath::IsFinite(CursorScale) ? FMath::Clamp(CursorScale, .75f, 2.f) : 1.f;
}

void URogueSettings::SetCameraWidth(float Value)
{
    if (!FMath::IsFinite(Value)) return;
    const float Next = FMath::Clamp(Value, 760.f, 1500.f);
    if (!FMath::IsNearlyEqual(CameraWidth, Next)) { CameraWidth = Next; Save(); }
}

void URogueSettings::SetInterfaceScale(float Value)
{
    if (!FMath::IsFinite(Value)) return;
    const float Next = FMath::Clamp(Value, 1.f, 1.35f);
    if (!FMath::IsNearlyEqual(InterfaceScale, Next)) { InterfaceScale = Next; Save(); }
}

void URogueSettings::SetCombatEffectsScale(float Value)
{
    if (!FMath::IsFinite(Value)) return;
    const float Next = FMath::Clamp(Value, 0.f, 1.f);
    if (!FMath::IsNearlyEqual(CombatEffectsScale, Next)) { CombatEffectsScale = Next; Save(); }
}

void URogueSettings::SetCameraShakeScale(float Value)
{
    if (!FMath::IsFinite(Value)) return;
    const float Next = FMath::Clamp(Value, 0.f, 1.f);
    if (!FMath::IsNearlyEqual(CameraShakeScale, Next)) { CameraShakeScale = Next; Save(); }
}
void URogueSettings::Save()
{
    if (!bPersistent || !GConfig || PreferencesPath.IsEmpty()) return;
    GConfig->SetFloat(RoguePreferences::Section, TEXT("CameraWidth"), CameraWidth, PreferencesPath);
    GConfig->SetFloat(RoguePreferences::Section, TEXT("InterfaceScale"), InterfaceScale, PreferencesPath);
    GConfig->SetFloat(RoguePreferences::Section, TEXT("CombatEffectsScale"), CombatEffectsScale, PreferencesPath);
    GConfig->SetFloat(RoguePreferences::Section, TEXT("CameraShakeScale"), CameraShakeScale, PreferencesPath);
    GConfig->SetFloat(RoguePreferences::Section, TEXT("MasterVolume"), MasterVolume, PreferencesPath);
    GConfig->SetFloat(RoguePreferences::Section, TEXT("SoundEffectsVolume"), SoundEffectsVolume, PreferencesPath);
    GConfig->SetBool(RoguePreferences::Section,TEXT("ShowDamageNumbers"),bShowDamageNumbers,PreferencesPath);
    GConfig->SetBool(RoguePreferences::Section,TEXT("ShowCriticalNumbers"),bShowCriticalNumbers,PreferencesPath);
    GConfig->SetBool(RoguePreferences::Section,TEXT("ShowHealingNumbers"),bShowHealingNumbers,PreferencesPath);
    GConfig->SetFloat(RoguePreferences::Section,TEXT("CursorScale"),CursorScale,PreferencesPath);
    GConfig->SetBool(RoguePreferences::Section,TEXT("HighlightCursor"),bHighlightCursor,PreferencesPath);
    GConfig->SetBool(RoguePreferences::Section,TEXT("ConfineCursor"),bConfineCursor,PreferencesPath);
    for (int32 Index=0;Index<UE_ARRAY_COUNT(GroundItemLabels);++Index)
        GConfig->SetBool(RoguePreferences::Section,RoguePreferences::GroundLabelKeys[Index],GroundItemLabels[Index],PreferencesPath);
    GConfig->Flush(false, PreferencesPath);
}

void URogueSettings::SetMasterVolume(float Value)
{
    if (!FMath::IsFinite(Value)) return;
    const float Next=FMath::Clamp(Value,0.f,1.f);
    if (!FMath::IsNearlyEqual(MasterVolume,Next)) { MasterVolume=Next;FRogueAudio::RefreshVolumes(this);Save(); }
}

void URogueSettings::SetSoundEffectsVolume(float Value)
{
    if (!FMath::IsFinite(Value)) return;
    const float Next=FMath::Clamp(Value,0.f,1.f);
    if (!FMath::IsNearlyEqual(SoundEffectsVolume,Next)) { SoundEffectsVolume=Next;FRogueAudio::RefreshVolumes(this);Save(); }
}

void URogueSettings::RestoreDefaults()
{
    CameraWidth=1030.f;InterfaceScale=1.f;CombatEffectsScale=.45f;CameraShakeScale=.35f;
    MasterVolume=1.f;SoundEffectsVolume=1.f;
    bShowDamageNumbers=bShowCriticalNumbers=bShowHealingNumbers=true;
    CursorScale=1.f;bHighlightCursor=bConfineCursor=false;
    for (bool& bShow : GroundItemLabels) bShow=true;
    FRogueAudio::RefreshVolumes(this);Save();
}

void URogueSettings::RestoreCategoryDefaults(ERogueSettingsCategory Category)
{
    switch (Category)
    {
    case ERogueSettingsCategory::Gameplay:
        CameraWidth=1030.f;bShowDamageNumbers=bShowCriticalNumbers=bShowHealingNumbers=true;break;
    case ERogueSettingsCategory::LootFilter:
        for (bool& bShow : GroundItemLabels) bShow=true;
        break;
    case ERogueSettingsCategory::Accessibility:
        CursorScale=1.f;bHighlightCursor=false;CameraShakeScale=.35f;break;
    case ERogueSettingsCategory::Graphics: CombatEffectsScale=.45f;break;
    case ERogueSettingsCategory::Audio:
        MasterVolume=SoundEffectsVolume=1.f;FRogueAudio::RefreshVolumes(this);break;
    case ERogueSettingsCategory::Text: InterfaceScale=1.f;break;
    case ERogueSettingsCategory::Display: bConfineCursor=false;break;
    // Keyboard bindings and live video modes have their own reset operations.
    case ERogueSettingsCategory::Controls: return;
    default: return;
    }
    Save();
}

void URogueSettings::SetCursorScale(float Value)
{
    if (!FMath::IsFinite(Value)) return;
    const float Next=FMath::Clamp(Value,.75f,2.f);
    if (!FMath::IsNearlyEqual(CursorScale,Next)) { CursorScale=Next;Save(); }
}

void URogueSettings::SetHighlightCursor(bool bEnabled)
{ if (bHighlightCursor!=bEnabled) { bHighlightCursor=bEnabled;Save(); } }

void URogueSettings::SetConfineCursor(bool bEnabled)
{ if (bConfineCursor!=bEnabled) { bConfineCursor=bEnabled;Save(); } }

bool URogueSettings::ShouldShowGroundItemLabel(ERogueRarity Rarity) const
{
    const int32 Index=static_cast<int32>(Rarity);
    return Index>=0 && Index<UE_ARRAY_COUNT(GroundItemLabels) ? GroundItemLabels[Index] : true;
}

void URogueSettings::SetShowGroundItemLabel(ERogueRarity Rarity,bool bShow)
{
    const int32 Index=static_cast<int32>(Rarity);
    if (Index>=0 && Index<UE_ARRAY_COUNT(GroundItemLabels) && GroundItemLabels[Index]!=bShow)
    { GroundItemLabels[Index]=bShow;Save(); }
}

void URogueSettings::SetShowDamageNumbers(bool bShow)
{if(bShowDamageNumbers!=bShow){bShowDamageNumbers=bShow;Save();}}
void URogueSettings::SetShowCriticalNumbers(bool bShow)
{if(bShowCriticalNumbers!=bShow){bShowCriticalNumbers=bShow;Save();}}
void URogueSettings::SetShowHealingNumbers(bool bShow)
{if(bShowHealingNumbers!=bShow){bShowHealingNumbers=bShow;Save();}}
