#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDescentPool.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueLobbyLayout.h"
#include "RogueProgression.h"
#include "RogueMaps.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDescentPoolEdgeTest,"ProjectRogue.Lobby.DescentPoolEntryAndCancellation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDescentPoolEdgeTest::RunTest(const FString& Parameters)
{
    FRogueDescentPoolEntry Entry;
    TestFalse(TEXT("Walking beside the basin does not open Destinations"),Entry.Update(false,true,true));
    TestFalse(TEXT("Crossing the shoreline guard alone does not open Destinations"),Entry.Update(false,false,true));
    TestTrue(TEXT("Deliberate inner-water entry opens once"),Entry.Update(true,false,true));
    TestFalse(TEXT("Remaining in the water cannot open another menu"),Entry.Update(true,false,true));
    Entry.SuppressUntilExit();
    TestFalse(TEXT("Cancelling leaves the entry consumed"),Entry.IsArmed());
    TestFalse(TEXT("Movement around the inner boundary after cancel cannot immediately reopen"),Entry.Update(false,false,true));
    TestFalse(TEXT("Returning to the inner zone without leaving the basin remains suppressed"),Entry.Update(true,false,true));
    TestFalse(TEXT("Leaving the wider guard only rearms"),Entry.Update(false,true,true));
    TestTrue(TEXT("A subsequent deliberate entry can reopen Destinations"),Entry.Update(true,false,true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDescentPoolModalTest,"ProjectRogue.Lobby.DescentPoolModalAndReturnGate",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDescentPoolModalTest::RunTest(const FString& Parameters)
{
    FRogueDescentPoolEntry Entry;
    TestFalse(TEXT("Startup or another modal cannot trigger destination opening"),Entry.Update(true,false,false));
    TestFalse(TEXT("Closing that modal while in the water does not trigger a new menu"),Entry.Update(true,false,true));
    Entry.Update(false,true,false);
    TestTrue(TEXT("Fresh re-entry after a modal is available"),Entry.Update(true,false,true));
    Entry.Reset();
    TestTrue(TEXT("Returning to the lobby starts a fresh, non-saved entry state"),Entry.IsArmed());
    TestFalse(TEXT("An arrival on land does not launch a menu or expedition"),Entry.Update(false,true,true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLobbyServiceFlowTest,"ProjectRogue.Lobby.LiveServicesAndPoolDestinationTransaction",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLobbyServiceFlowTest::RunTest(const FString& Parameters)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated lobby service world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL())){World->DestroyWorld(false);GEngine->DestroyWorldContext(World);return false;}
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    if(!TestNotNull(TEXT("Service mode"),Mode)||!TestNotNull(TEXT("Lobby hero"),Hero))return false;
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
    TestFalse(TEXT("Service review cannot write player progress"),Mode->Progression->IsPersistentProfile());
    for(int32 Index=1;Index<RogueLobbyLayout::StationCount;++Index)
    {
        Mode->SanctuaryFocus=INDEX_NONE;Hero->SetActorLocation(RogueLobbyLayout::StationApproach(Index));Mode->RefreshInteractionFocus();
        FRogueInteractionPrompt Prompt;
        if(!TestTrue(TEXT("Every preparation service remains reachable"),Mode->GetFocusedInteraction(Prompt)))return false;
        TestEqual(TEXT("The physical station retains its stable identity"),Prompt.TargetId,FName(RogueLobbyLayout::Stations()[Index].Id));
        if(Index==3)TestEqual(TEXT("The bonfire opens the established Campfire"),Prompt.ObjectName,FString(TEXT("Campfire")));
        if(Index==8)TestEqual(TEXT("The existing journal is reached through achievements"),Prompt.Action,FString(TEXT("View achievements")));
        Mode->InteractSanctuary();TestTrue(TEXT("The shared service route still opens a menu"),Mode->bSanctuaryMenuOpen);
        TestFalse(TEXT("Open menus suppress the world interaction row"),Mode->GetFocusedInteraction(Prompt));
        Mode->CloseSanctuaryMenu();
    }
    Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));Mode->Tick(0.f);
    TestFalse(TEXT("Shoreline proximity never opens the destination menu"),Mode->bSanctuaryMenuOpen);
    Mode->InteractSanctuary();TestFalse(TEXT("Interact cannot bypass deliberate water entry"),Mode->bSanctuaryMenuOpen);
    const FName PreviousMap=Mode->SelectedMapId;const int32 PreviousObols=Mode->Progression->Obols;
    Hero->SetActorLocation(RogueLobbyLayout::ToWorld(170,930));Mode->Tick(0.f);
    TestTrue(TEXT("Walking into the pool opens Destinations while retaining preparation"),Mode->bSanctuaryMenuOpen&&Mode->IsPoolDestinationSession()&&Mode->Phase==ERoguePhase::Preparation);
    TestEqual(TEXT("Opening the pool consumes no resources"),Mode->Progression->Obols,PreviousObols);
    TestFalse(TEXT("A newly opened menu cannot inherit the activation that opened it"),Mode->BeginDescentFromPool());
    Mode->Tick(0.f);
    TestFalse(TEXT("A locked chapter cannot replace the runnable destination"),Mode->SelectExpedition(RogueMaps::Dunes()));
    TestTrue(TEXT("Real victory unlocks the second destination"),Mode->Progression->RecordExpeditionVictory(RogueMaps::Shores()));
    TestTrue(TEXT("An unlocked chapter may be previewed through the existing route"),Mode->SelectExpedition(RogueMaps::Dunes()));
    Mode->CloseSanctuaryMenu();
    TestEqual(TEXT("Cancelling restores the previously committed destination"),Mode->SelectedMapId,PreviousMap);
    Mode->Tick(0.f);TestFalse(TEXT("Cancelling in the water does not immediately reopen"),Mode->bSanctuaryMenuOpen);
    Hero->SetActorLocation(RogueLobbyLayout::StationApproach(0));Mode->Tick(0.f);
    TestTrue(TEXT("Leaving the outer water guard rearms a new approach"),Mode->IsDescentPoolEntryArmed());
    Hero->SetActorLocation(RogueLobbyLayout::ToWorld(170,930));Mode->Tick(0.f);Mode->Tick(0.f);
    TestTrue(TEXT("Deliberate re-entry opens a fresh destination session"),Mode->bSanctuaryMenuOpen&&Mode->IsPoolDestinationSession());
    TestTrue(TEXT("The destination stays selectable before confirmation"),Mode->SelectExpedition(RogueMaps::Dunes()));
    TestTrue(TEXT("Explicit Enter begins the controlled departure"),Mode->BeginDescentFromPool());
    TestFalse(TEXT("Repeated Enter cannot create another departure"),Mode->BeginDescentFromPool());
    Mode->StartRun();TestTrue(TEXT("Direct duplicate start cannot bypass the active fade"),Mode->Phase==ERoguePhase::Preparation);
    Mode->Tick(.1f);Mode->Tick(.1f);
    TestTrue(TEXT("The departure fades while the lobby still owns the world"),Mode->Phase==ERoguePhase::Preparation&&Mode->GetDescentPoolFadeOpacity()>0.f&&Mode->GetDescentPoolFadeOpacity()<1.f);
    Mode->Tick(.1f);Mode->Tick(.1f);Mode->Tick(.1f);
    TestTrue(TEXT("The controlled departure starts the actual chosen expedition once"),Mode->Phase==ERoguePhase::Playing&&Mode->ActiveMapId==RogueMaps::Dunes()&&!Mode->IsDescentPoolDeparturePending());
    TestEqual(TEXT("Entering the expedition preserves the account's preparation balance"),Mode->Progression->Obols,PreviousObols);
    return true;
}
#endif
