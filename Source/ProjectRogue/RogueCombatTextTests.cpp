#if WITH_DEV_AUTOMATION_TESTS
#include "RogueCombatTextSubsystem.h"
#include "RogueSettings.h"
#include "RogueHero.h"
#include "RogueSummon.h"
#include "RogueGameMode.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "HAL/FileManager.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextBufferTest,"ProjectRogue.CombatText.BoundedExactDeltasAndRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextBufferTest::RunTest(const FString& Parameters)
{
    auto* World=NewObject<UWorld>();auto* Text=NewObject<URogueCombatTextSubsystem>(World);
    const FVector Position(200,400,0);
    Text->Add(Position,0,ERogueCombatTextKind::Healing,false);
    Text->Add(Position,-1,ERogueCombatTextKind::NormalDamage,false);
    Text->Add(Position,std::numeric_limits<float>::quiet_NaN(),ERogueCombatTextKind::NormalDamage,false);
    Text->Add(Position,std::numeric_limits<float>::infinity(),ERogueCombatTextKind::CriticalDamage,false);
    TestEqual(TEXT("Zero, negative and non-finite deltas produce no labels"),Text->GetEvents().Num(),0);
    Text->Add(Position,12.25f,ERogueCombatTextKind::CriticalDamage,false);
    Text->Add(Position,8.f,ERogueCombatTextKind::CriticalDamage,true);
    Text->Add(Position,2.5f,ERogueCombatTextKind::Healing,false);
    TestEqual(TEXT("Critical health and healing create events while shield damage stays hidden"),Text->GetEvents().Num(),2);
    TestEqual(TEXT("Exact raw health delta is retained despite shortened display"),Text->GetEvents()[0].Amount,12.25f);
    TestFalse(TEXT("A critical shield hit creates no critical event"),Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::CriticalDamage&&E.Amount==8.f;}));
    TestTrue(TEXT("Simultaneous feedback receives separate stack positions"),Text->GetEvents()[0].StackOffset!=Text->GetEvents()[1].StackOffset);
    Text->ApplyWorldOffset(FVector(-100,30,0));
    TestTrue(TEXT("World rebasing keeps every event on its hit location"),Text->GetEvents()[0].WorldLocation.Equals(Position+FVector(-100,30,0)));
    for(int32 I=0;I<300;++I)Text->Add(FVector(I*10,0,0),4,ERogueCombatTextKind::NormalDamage,false);
    TestEqual(TEXT("A dense combat burst respects the 96-event memory/draw budget"),Text->GetEvents().Num(),URogueCombatTextSubsystem::MaxEvents);
    TestTrue(TEXT("Ordinary hits do not evict active healing or critical feedback first"),Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::Healing;})&&Text->GetEvents().ContainsByPredicate([](const auto& E){return E.Kind==ERogueCombatTextKind::CriticalDamage;}));
    Text->Clear();
    auto* Recipient=NewObject<UTexture2D>();auto* OtherRecipient=NewObject<UTexture2D>();
    Text->Add(Position,.1f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    Text->Add(Position,.2f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    Text->Add(Position,.4f,ERogueCombatTextKind::NormalDamage,false,OtherRecipient);
    TestEqual(TEXT("Tiny ticks batch only for the same recipient"),Text->GetEvents().Num(),2);
    TestTrue(TEXT("Batched ticks retain their actual summed delta"),FMath::IsNearlyEqual(Text->GetEvents()[0].Amount,.3f));
    Text->Clear();
    for(int32 I=0;I<240;++I)Text->Add(Position,.05f,ERogueCombatTextKind::NormalDamage,true,Recipient);
    Text->Add(Position,8.f,ERogueCombatTextKind::CriticalDamage,true,Recipient);
    TestTrue(TEXT("Repeated bleed-sized and critical shield hits create zero events"),Text->GetEvents().IsEmpty());
    Text->Add(Position,.1f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    Text->Add(Position,.2f,ERogueCombatTextKind::NormalDamage,false,Recipient);
    TestEqual(TEXT("Normal tiny health ticks still batch after hidden shield damage"),Text->GetEvents().Num(),1);
    TestTrue(TEXT("Hidden shield ticks cannot merge into health damage"),FMath::IsNearlyEqual(Text->GetEvents()[0].Amount,.3f));
    TestEqual(TEXT("A small positive hit stays numeric and never formats as zero"),URogueCombatTextSubsystem::FormatAmount(.001f),FString(TEXT("0.01")));
    TestEqual(TEXT("Small healing keeps a readable fractional value"),URogueCombatTextSubsystem::FormatAmount(.25f),FString(TEXT("0.25")));
    Text->Clear();
    for(int32 I=0;I<8;++I)Text->Add(Position,123.f,I==7?ERogueCombatTextKind::CriticalDamage:ERogueCombatTextKind::NormalDamage,false);
    bool bSeparated=true;
    for(int32 A=0;A<Text->GetEvents().Num();++A)for(int32 B=A+1;B<Text->GetEvents().Num();++B)
    {
        const auto& First=Text->GetEvents()[A];const auto& Second=Text->GetEvents()[B];
        // Three digits occupy 36 pixels; the critical burst adds 18 more. The
        // occupied bounds include a two-pixel dark outline around each label.
        const float HalfWidthA=(A==7?54.f:36.f)*.5f+1.f,HalfWidthB=(B==7?54.f:36.f)*.5f+1.f;
        bSeparated&=FMath::Abs(First.StackOffset.Y-Second.StackOffset.Y)>=18.f||FMath::Abs(First.StackOffset.X-Second.StackOffset.X)>=HalfWidthA+HalfWidthB;
    }
    TestTrue(TEXT("Eight simultaneous three-digit hits, including a critical burst, have non-overlapping pixel bounds"),bSeparated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextPauseTest,"ProjectRogue.CombatText.PauseLifetimeAndImmediateVisibility",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextPauseTest::RunTest(const FString& Parameters)
{
    auto* World=NewObject<UWorld>();auto* Text=NewObject<URogueCombatTextSubsystem>(World);
    auto* Settings=NewObject<URogueSettings>(NewObject<UGameInstance>());
    for(auto Kind:{ERogueCombatTextKind::NormalDamage,ERogueCombatTextKind::CriticalDamage,ERogueCombatTextKind::Healing})Text->Add(FVector::ZeroVector,3,Kind,false);
    Text->Advance(.25f,true,Settings);
    Text->Advance(40.f,false,Settings);
    TestEqual(TEXT("Paused simulation freezes feedback ages"),Text->GetEvents()[0].Age,.25f);
    Settings->SetShowDamageNumbers(false);
    TestFalse(TEXT("Normal damage hides immediately without waiting for another tick"),Text->IsVisible(ERogueCombatTextKind::NormalDamage,Settings));
    TestTrue(TEXT("Critical visibility is independent of normal damage"),Text->IsVisible(ERogueCombatTextKind::CriticalDamage,Settings));
    Text->Advance(0,false,Settings);
    TestEqual(TEXT("Disabling a category also clears its old paused events"),Text->GetEvents().Num(),2);
    Settings->SetShowDamageNumbers(true);
    Text->Advance(0,false,Settings);
    TestEqual(TEXT("Re-enabling cannot resurrect expired/hidden labels"),Text->GetEvents().Num(),2);
    Settings->SetShowCriticalNumbers(false);Text->Advance(0,false,Settings);
    TestEqual(TEXT("Critical switch leaves healing visible"),Text->GetEvents().Num(),1);
    Text->Advance(2.f,true,Settings);
    TestTrue(TEXT("Feedback expires when gameplay resumes"),Text->GetEvents().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextPreferencesTest,"ProjectRogue.CombatText.IndependentSwitchesPersistAndDefaultOn",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextPreferencesTest::RunTest(const FString& Parameters)
{
    auto* Instance=NewObject<UGameInstance>();auto* Settings=NewObject<URogueSettings>(Instance);
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Automation")/FString::Printf(TEXT("CombatTextPreferences-%s.ini"),*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    FConfigFile Empty;GConfig->LoadFile(Path,&Empty);
    Settings->bPersistent=true;Settings->PreferencesPath=Path;Settings->Load();
    TestTrue(TEXT("New and old preference files default all combat categories on"),Settings->bShowDamageNumbers&&Settings->bShowCriticalNumbers&&Settings->bShowHealingNumbers);
    Settings->SetShowDamageNumbers(false);Settings->SetShowHealingNumbers(false);
    GConfig->UnloadFile(Path);GConfig->LoadFile(Path);
    auto* Reloaded=NewObject<URogueSettings>(Instance);Reloaded->bPersistent=true;Reloaded->PreferencesPath=Path;Reloaded->Load();
    TestTrue(TEXT("Independent switches survive a real configuration reload"),!Reloaded->bShowDamageNumbers&&Reloaded->bShowCriticalNumbers&&!Reloaded->bShowHealingNumbers);
    Reloaded->SetShowCriticalNumbers(false);Reloaded->RestoreDefaults();
    GConfig->UnloadFile(Path);GConfig->LoadFile(Path);
    auto* Defaults=NewObject<URogueSettings>(Instance);Defaults->bPersistent=true;Defaults->PreferencesPath=Path;Defaults->Load();
    TestTrue(TEXT("Restore defaults persists all three on states"),Defaults->bShowDamageNumbers&&Defaults->bShowCriticalNumbers&&Defaults->bShowHealingNumbers);
    GConfig->UnloadFile(Path);IFileManager::Get().Delete(*Path,false,true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatTextHealingTest,"ProjectRogue.CombatText.HeroAndAllyShowOnlyActualHealing",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCombatTextHealingTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Text=World->GetSubsystem<URogueCombatTextSubsystem>();
    auto* Game=World->SpawnActor<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();auto* Ally=World->SpawnActor<ARogueSummon>();
    if(!TestNotNull(TEXT("Combat text exists in a game world"),Text)||!Game||!Hero||!Ally)return false;
    Game->Phase=ERoguePhase::Playing;Game->Hero=Hero;Hero->Mode=Game;
    Hero->Stats.MaxHealth=100;Hero->Health=97;
    Hero->Heal(1000);
    TestEqual(TEXT("Hero healing clamps to missing health"),Hero->Health,100.f);
    if(!TestEqual(TEXT("A real hero heal emits one event"),Text->GetEvents().Num(),1))return false;
    TestEqual(TEXT("Hero label records actual healing rather than attempted healing"),Text->GetEvents().Last().Amount,3.f);
    Hero->Heal(1000);Hero->Heal(0);
    TestEqual(TEXT("Hero overheal and zero healing emit no extra labels"),Text->GetEvents().Num(),1);
    Ally->Mode=Game;Ally->bActive=true;Ally->MaxHealth=100;Ally->Health=98;
    Ally->Heal(1000);
    TestEqual(TEXT("Ally healing also clamps before displaying"),Ally->Health,100.f);
    if(!TestEqual(TEXT("A real ally heal emits its own event"),Text->GetEvents().Num(),2))return false;
    TestEqual(TEXT("Ally label records only restored health"),Text->GetEvents().Last().Amount,2.f);
    Ally->Heal(1000);Ally->Heal(-10);
    TestEqual(TEXT("Ally overheal and invalid healing do not add feedback"),Text->GetEvents().Num(),2);
    Game->Phase=ERoguePhase::Paused;Hero->Health=90;Ally->Health=90;Hero->Heal(100);Ally->Heal(100);
    TestEqual(TEXT("Paused healing cannot mutate health or emit events"),Text->GetEvents().Num(),2);
    TestEqual(TEXT("Hero health stays fixed while paused"),Hero->Health,90.f);
    TestEqual(TEXT("Ally health stays fixed while paused"),Ally->Health,90.f);
    return true;
}
#endif
