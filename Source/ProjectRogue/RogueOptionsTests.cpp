#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSettings.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/FileManager.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAudioPreferencesTest,"ProjectRogue.Audio.VolumePreferencesPersistClampAndRestore",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAudioPreferencesTest::RunTest(const FString& Parameters)
{
    auto* Instance=NewObject<UGameInstance>();auto* First=NewObject<URogueSettings>(Instance);
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Automation")/FString::Printf(TEXT("AudioPreferences-%s.ini"),*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    // Production GameUserSettings is registered by engine startup. Register
    // this isolated file explicitly too: UE 5.8 does not create unknown files
    // through GConfig::SetFloat, and ad-hoc Find reads are deliberately NoSave.
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    FConfigFile Empty;GConfig->LoadFile(Path,&Empty);
    First->bPersistent=true;First->PreferencesPath=Path;
    First->SetCameraWidth(1200.f);First->SetInterfaceScale(1.25f);First->SetCombatEffectsScale(.2f);First->SetCameraShakeScale(.1f);
    First->SetMasterVolume(.6f);First->SetSoundEffectsVolume(.35f);
    TestTrue(TEXT("Master and SFX multiply without changing authored cue gain"),FMath::IsNearlyEqual(First->GetEffectsGain(),.21f,1.e-6f));
    TestTrue(TEXT("Preference setters flush an isolated configuration file"),IFileManager::Get().FileExists(*Path));
    // Release the config cache and construct a new settings object: this proves
    // a disk reload, rather than reading the first object's resident values.
    GConfig->UnloadFile(Path);
    GConfig->LoadFile(Path);
    auto* Reloaded=NewObject<URogueSettings>(Instance);Reloaded->bPersistent=true;Reloaded->PreferencesPath=Path;Reloaded->Load();
    TestEqual(TEXT("Master volume survives disk reload"),Reloaded->MasterVolume,.6f);
    TestEqual(TEXT("Sound effects survive disk reload"),Reloaded->SoundEffectsVolume,.35f);
    TestEqual(TEXT("Camera preference survives alongside audio"),Reloaded->CameraWidth,1200.f);
    TestEqual(TEXT("Text preference survives alongside audio"),Reloaded->InterfaceScale,1.25f);
    Reloaded->SetSoundEffectsVolume(-2.f);TestEqual(TEXT("SFX clamps below zero to a true mute"),Reloaded->GetEffectsGain(),0.f);
    Reloaded->SetSoundEffectsVolume(4.f);TestEqual(TEXT("SFX clamps above one"),Reloaded->SoundEffectsVolume,1.f);
    Reloaded->SetMasterVolume(0.f);TestEqual(TEXT("Master zero independently mutes"),Reloaded->GetEffectsGain(),0.f);
    Reloaded->SetMasterVolume(std::numeric_limits<float>::quiet_NaN());TestEqual(TEXT("Invalid master input cannot poison the mix"),Reloaded->MasterVolume,0.f);
    Reloaded->SetSoundEffectsVolume(std::numeric_limits<float>::infinity());TestEqual(TEXT("Invalid SFX input cannot poison the mix"),Reloaded->SoundEffectsVolume,1.f);
    Reloaded->RestoreDefaults();GConfig->UnloadFile(Path);
    GConfig->LoadFile(Path);
    auto* Defaults=NewObject<URogueSettings>(Instance);Defaults->bPersistent=true;Defaults->PreferencesPath=Path;Defaults->Load();
    TestTrue(TEXT("Restore defaults persists both audio channels and viewing defaults"),Defaults->MasterVolume==1.f&&Defaults->SoundEffectsVolume==1.f&&Defaults->CameraWidth==1030.f&&Defaults->InterfaceScale==1.f&&Defaults->CombatEffectsScale==.45f&&Defaults->CameraShakeScale==.35f);
    GConfig->UnloadFile(Path);IFileManager::Get().Delete(*Path,false,true);
    return true;
}
#endif
