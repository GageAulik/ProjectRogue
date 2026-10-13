#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSettings.h"
#include "RogueDisplaySettings.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueExpandedPreferencesTest,"ProjectRogue.Settings.CategoryDefaultsAndExtendedPreferencesPersist",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueExpandedPreferencesTest::RunTest(const FString& Parameters)
{
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Automation")/
        FString::Printf(TEXT("ExtendedPreferences-%s.ini"),*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    FConfigFile Empty;GConfig->LoadFile(Path,&Empty);
    auto* Instance=NewObject<UGameInstance>();auto* First=NewObject<URogueSettings>(Instance);
    First->bPersistent=true;First->PreferencesPath=Path;
    // An unrelated persisted decision must remain byte-for-byte in its own key.
    GConfig->SetString(TEXT("UnrelatedPreferences"),TEXT("ConsentDecision"),TEXT("declined"),Path);
    First->SetMasterVolume(.31f);First->SetSoundEffectsVolume(.42f);
    First->SetCameraWidth(900.f);First->SetInterfaceScale(1.24f);First->SetCombatEffectsScale(.23f);First->SetCameraShakeScale(.12f);
    First->SetShowDamageNumbers(false);First->SetShowCriticalNumbers(false);First->SetShowHealingNumbers(false);
    First->SetCursorScale(1.6f);First->SetHighlightCursor(true);First->SetConfineCursor(true);
    for (int32 Index=0;Index<5;++Index) First->SetShowGroundItemLabel(static_cast<ERogueRarity>(Index),Index%2==1);
    GConfig->UnloadFile(Path);GConfig->LoadFile(Path);
    auto* Reloaded=NewObject<URogueSettings>(Instance);Reloaded->bPersistent=true;Reloaded->PreferencesPath=Path;Reloaded->Load();
    TestEqual(TEXT("Cursor size survives disk reload"),Reloaded->CursorScale,1.6f);
    TestTrue(TEXT("Cursor highlighting and confinement survive disk reload"),Reloaded->bHighlightCursor&&Reloaded->bConfineCursor);
    for (int32 Index=0;Index<5;++Index)
        TestEqual(*FString::Printf(TEXT("Ground rarity %d persists independently"),Index),Reloaded->ShouldShowGroundItemLabel(static_cast<ERogueRarity>(Index)),Index%2==1);
    TestTrue(TEXT("Unknown future rarities remain visible"),Reloaded->ShouldShowGroundItemLabel(static_cast<ERogueRarity>(255)));
    Reloaded->SetShowGroundItemLabel(static_cast<ERogueRarity>(255),false);
    TestFalse(TEXT("Invalid rarity writes cannot alter Common"),Reloaded->ShouldShowGroundItemLabel(ERogueRarity::Common));
    Reloaded->SetCursorScale(std::numeric_limits<float>::quiet_NaN());
    TestEqual(TEXT("Invalid cursor scale cannot poison saved settings"),Reloaded->CursorScale,1.6f);
    Reloaded->SetCursorScale(-1.f);TestEqual(TEXT("Cursor scale clamps at readable lower limit"),Reloaded->CursorScale,.75f);
    Reloaded->SetCursorScale(4.f);TestEqual(TEXT("Cursor scale clamps at supported upper limit"),Reloaded->CursorScale,2.f);

    Reloaded->RestoreCategoryDefaults(ERogueSettingsCategory::Audio);
    TestTrue(TEXT("Audio reset restores both gains"),Reloaded->MasterVolume==1.f&&Reloaded->SoundEffectsVolume==1.f);
    TestTrue(TEXT("Audio reset preserves other categories"),Reloaded->CameraWidth==900.f&&Reloaded->InterfaceScale==1.24f
        &&Reloaded->CombatEffectsScale==.23f&&Reloaded->CursorScale==2.f&&!Reloaded->bShowDamageNumbers
        &&Reloaded->bConfineCursor&&!Reloaded->ShouldShowGroundItemLabel(ERogueRarity::Common));
    Reloaded->RestoreCategoryDefaults(ERogueSettingsCategory::Accessibility);
    TestTrue(TEXT("Accessibility reset restores cursor and shake only"),Reloaded->CursorScale==1.f&&!Reloaded->bHighlightCursor
        &&Reloaded->CameraShakeScale==.35f&&Reloaded->bConfineCursor&&Reloaded->CombatEffectsScale==.23f);
    Reloaded->RestoreCategoryDefaults(ERogueSettingsCategory::Gameplay);
    TestTrue(TEXT("Gameplay reset restores zoom and all number categories"),Reloaded->CameraWidth==1030.f
        &&Reloaded->bShowDamageNumbers&&Reloaded->bShowCriticalNumbers&&Reloaded->bShowHealingNumbers);
    Reloaded->RestoreCategoryDefaults(ERogueSettingsCategory::Graphics);
    TestTrue(TEXT("Graphics reset preserves text preference"),Reloaded->CombatEffectsScale==.45f&&Reloaded->InterfaceScale==1.24f);
    Reloaded->RestoreCategoryDefaults(ERogueSettingsCategory::Text);
    TestEqual(TEXT("Text reset restores reading scale"),Reloaded->InterfaceScale,1.f);
    Reloaded->RestoreCategoryDefaults(ERogueSettingsCategory::LootFilter);
    for (int32 Index=0;Index<5;++Index) TestTrue(TEXT("Loot reset enables every rarity label"),Reloaded->ShouldShowGroundItemLabel(static_cast<ERogueRarity>(Index)));
    TestTrue(TEXT("Loot reset preserves confinement"),Reloaded->bConfineCursor);
    Reloaded->RestoreCategoryDefaults(ERogueSettingsCategory::Controls);
    TestTrue(TEXT("Controls reset leaves display confinement alone"),Reloaded->bConfineCursor);
    Reloaded->SetMasterVolume(.27f);Reloaded->RestoreCategoryDefaults(ERogueSettingsCategory::Display);
    TestFalse(TEXT("Display reset releases confinement"),Reloaded->bConfineCursor);
    TestEqual(TEXT("Display reset preserves audio preferences"),Reloaded->MasterVolume,.27f);
    Reloaded->RestoreDefaults();
    GConfig->UnloadFile(Path);GConfig->LoadFile(Path);
    auto* Defaults=NewObject<URogueSettings>(Instance);Defaults->bPersistent=true;Defaults->PreferencesPath=Path;Defaults->Load();
    TestTrue(TEXT("Global defaults persist cursor and confinement defaults"),Defaults->CursorScale==1.f&&!Defaults->bHighlightCursor&&!Defaults->bConfineCursor);
    for (int32 Index=0;Index<5;++Index) TestTrue(TEXT("Global defaults persist all visible rarities"),Defaults->ShouldShowGroundItemLabel(static_cast<ERogueRarity>(Index)));
    FString Decision;GConfig->GetString(TEXT("UnrelatedPreferences"),TEXT("ConsentDecision"),Decision,Path);
    TestEqual(TEXT("Reset leaves unrelated persisted consent unchanged"),Decision,FString(TEXT("declined")));
    GConfig->UnloadFile(Path);IFileManager::Get().Delete(*Path,false,true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDisplayConfirmationTest,"ProjectRogue.Settings.DisplayConfirmationTimeoutAndRevert",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDisplayConfirmationTest::RunTest(const FString& Parameters)
{
    FRogueDisplayPreferences Original,Next;Next.Resolution=FIntPoint(1920,1080);Next.WindowMode=ERogueWindowMode::Fullscreen;Next.bVSync=true;
    FRogueDisplayConfirmation Preview;
    TestFalse(TEXT("Unchanged settings do not start a confirmation"),Preview.Begin(Original,Original,100.));
    auto Invalid=Next;Invalid.Resolution=FIntPoint(0,1080);
    TestFalse(TEXT("Invalid dimensions cannot begin preview"),Preview.Begin(Original,Invalid,100.));
    Invalid=Next;Invalid.WindowMode=static_cast<ERogueWindowMode>(255);
    TestFalse(TEXT("Invalid window mode cannot begin preview"),Preview.Begin(Original,Invalid,100.));
    TestTrue(TEXT("Changed display settings begin a temporary preview"),Preview.Begin(Original,Next,100.));
    TestEqual(TEXT("Initial countdown is fifteen seconds"),Preview.SecondsRemaining(100.),15.f);
    TestFalse(TEXT("A second preview cannot overwrite the rollback state"),Preview.Begin(Next,Original,104.));
    TestFalse(TEXT("Preview remains valid before deadline"),Preview.HasExpired(114.99));
    TestTrue(TEXT("Preview expires at deadline independently of game ticks"),Preview.HasExpired(115.));
    TestFalse(TEXT("An expired preview can never be kept"),Preview.Keep(115.));
    FRogueDisplayPreferences Restored;
    TestTrue(TEXT("Expired preview retains a rollback state"),Preview.Revert(Restored));
    TestTrue(TEXT("Rollback restores resolution, mode and VSync together"),Restored==Original);
    TestFalse(TEXT("Rollback is idempotent"),Preview.Revert(Restored));
    TestEqual(TEXT("Finished confirmation has no countdown"),Preview.SecondsRemaining(116.),0.f);
    TestTrue(TEXT("A fresh preview can begin after rollback"),Preview.Begin(Original,Next,200.));
    TestTrue(TEXT("Explicit Keep before deadline commits the transaction state"),Preview.Keep(203.));
    TestFalse(TEXT("A kept preview does not later revert"),Preview.HasExpired(300.)||Preview.Revert(Restored));
    TestTrue(TEXT("Cancel scenario begins"),Preview.Begin(Next,Original,400.));
    TestTrue(TEXT("Cancel restores previously accepted settings"),Preview.Revert(Restored)&&Restored==Next);
    TestFalse(TEXT("Invalid clock cannot start a preview"),Preview.Begin(Original,Next,std::numeric_limits<double>::quiet_NaN()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDisplayRecoveryTest,"ProjectRogue.Settings.DisplayPreviewRecoveryPersistsAndClears",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDisplayRecoveryTest::RunTest(const FString& Parameters)
{
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Automation")/
        FString::Printf(TEXT("DisplayRecovery-%s.ini"),*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    FConfigFile Empty;GConfig->LoadFile(Path,&Empty);
    FRogueDisplayPreferences Previous;Previous.Resolution=FIntPoint(1280,720);Previous.bVSync=true;
    TestTrue(TEXT("Known-good mode is durably recorded before preview"),RogueDisplayRecovery::Save(Path,Previous));
    // Use the engine's real config serializer (also used for window movement),
    // with an isolated output path and without applying a mode to this desktop.
    const TCHAR* EngineSection=TEXT("/Script/Engine.GameUserSettings");
    auto* EnginePreferences=NewObject<UGameUserSettings>();
    EnginePreferences->SetScreenResolution(FIntPoint(1920,1080));
    EnginePreferences->SetFullscreenMode(EWindowMode::Fullscreen);EnginePreferences->SetVSyncEnabled(false);
    EnginePreferences->SaveConfig(CPF_Config,*Path);
    GConfig->UnloadFile(Path);GConfig->LoadFile(Path);
    FRogueDisplayPreferences Recovered;
    TestTrue(TEXT("Interrupted preview can recover after disk reload despite an engine save"),RogueDisplayRecovery::Load(Path,Recovered));
    TestTrue(TEXT("Recovery retains prior resolution, mode and VSync"),Recovered==Previous);
    RogueDisplayRecovery::Clear(Path);GConfig->UnloadFile(Path);GConfig->LoadFile(Path);
    TestFalse(TEXT("Explicit completion clears pending recovery durably"),RogueDisplayRecovery::Load(Path,Recovered));
    int32 KeptWidth=0;GConfig->GetInt(EngineSection,TEXT("ResolutionSizeX"),KeptWidth,Path);
    TestEqual(TEXT("Clearing recovery does not overwrite the accepted engine configuration"),KeptWidth,1920);
    TestTrue(TEXT("A second preview can store a new rollback point"),RogueDisplayRecovery::Save(Path,Previous));
    GConfig->SetInt(TEXT("ProjectRogue.DisplayPreviewRecovery"),TEXT("WindowMode"),258,Path);
    TestFalse(TEXT("Corrupt persisted enum cannot wrap to a valid display mode"),RogueDisplayRecovery::Load(Path,Recovered));
    auto Invalid=Previous;Invalid.Resolution.X=0;
    TestFalse(TEXT("Invalid modes are never written as recovery targets"),RogueDisplayRecovery::Save(Path,Invalid));
    GConfig->UnloadFile(Path);IFileManager::Get().Delete(*Path,false,true);
    return true;
}
#endif
