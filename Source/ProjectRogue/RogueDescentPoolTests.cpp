#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyTestFixture.h"
#include "RogueProgression.h"
#include "RogueMaps.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace
{
struct FKeystoneFixture
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;
    ARogueHero* Hero=nullptr;
    TArray<RogueLobbyTestFixture::FPlacedProp> LobbyProps;
    FString InitializationError;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return false;
        if(!RogueLobbyTestFixture::CloneSavedProps(World,LobbyProps,InitializationError))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();
        if(!Mode||!Hero)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
        Hero->SetActorLocation(ARogueLobbyProp::ServiceApproach(Mode,0));Mode->RefreshInteractionFocus();
        return Mode->Progression!=nullptr;
    }
    ~FKeystoneFixture()
    {
        if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDescentPoolEdgeTest,"ProjectRogue.Lobby.KeystoneRequiresInteractionAndFreshConfirmation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDescentPoolEdgeTest::RunTest(const FString& Parameters)
{
    FKeystoneFixture F;const bool Initialized=F.Initialize();
    if(!TestTrue(TEXT("Isolated live keystone world with saved lobby actors: ")+F.InitializationError,Initialized))return false;
    for(int32 Tick=0;Tick<8;++Tick)F.Mode->Tick(.1f);
    TestFalse(TEXT("Walking up to or remaining beside the keystone cannot open Destinations"),F.Mode->bSanctuaryMenuOpen);
    FRogueInteractionPrompt Prompt;
    TestTrue(TEXT("The keystone has a normal nearby interaction prompt"),F.Mode->GetFocusedInteraction(Prompt)&&Prompt.TargetId==FName(TEXT("DescentGate")));
    F.Mode->InteractSanctuary();
    TestTrue(TEXT("Deliberate interaction opens the destination transaction"),F.Mode->bSanctuaryMenuOpen&&F.Mode->IsPoolDestinationSession());
    TestFalse(TEXT("The activation cannot confirm its newly opened destination screen"),F.Mode->BeginDescentFromPool());
    F.Mode->CloseSanctuaryMenu();F.Mode->Tick(.1f);
    TestFalse(TEXT("Cancelling beside the keystone never reopens the screen automatically"),F.Mode->bSanctuaryMenuOpen);
    F.Mode->InteractSanctuary();
    TestTrue(TEXT("A fresh interaction can reopen while the player remains beside the keystone"),F.Mode->bSanctuaryMenuOpen&&F.Mode->IsPoolDestinationSession());
    TestFalse(TEXT("Every reopened screen independently requires a fresh confirmation"),F.Mode->BeginDescentFromPool());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDescentPoolModalTest,"ProjectRogue.Lobby.KeystoneModalForgeAndLockGuards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDescentPoolModalTest::RunTest(const FString& Parameters)
{
    FKeystoneFixture F;const bool Initialized=F.Initialize();
    if(!TestTrue(TEXT("Isolated live modal guard world with saved lobby actors: ")+F.InitializationError,Initialized))return false;
    F.Mode->OpenSanctuaryMenu(3);F.Mode->InteractSanctuary();
    TestFalse(TEXT("The keystone cannot replace another open preparation modal"),F.Mode->IsPoolDestinationSession());
    F.Mode->CloseSanctuaryMenu();F.Mode->bRunOverviewOpen=true;F.Mode->RefreshInteractionFocus();F.Mode->InteractSanctuary();
    TestFalse(TEXT("An inspection modal blocks keystone interaction"),F.Mode->bSanctuaryMenuOpen);
    F.Mode->bRunOverviewOpen=false;F.Mode->RefreshInteractionFocus();F.Mode->InteractSanctuary();F.Mode->Tick(0.f);
    TestFalse(TEXT("The destination selector cannot commit a locked chapter"),F.Mode->SelectExpedition(RogueMaps::Dunes()));
    const FName Original=F.Mode->SelectedMapId;F.Mode->SelectedMapId=RogueMaps::Dunes();
    TestFalse(TEXT("Confirmation independently rejects a locked destination"),F.Mode->BeginDescentFromPool());F.Mode->SelectedMapId=Original;
    FRandomStream ForgeRandom(144);
    const int32 ForgeItem=F.Mode->Progression->Inventory.Add(F.Mode->Progression->GenerateNamedItem(ForgeRandom,6,TEXT("Moonstring")));
    F.Mode->Progression->Obols=1000;
    if(!TestTrue(TEXT("The real public Forge API creates a paid pending decision in the transient profile"),
        F.Mode->Progression->BeginReroll(ForgeItem,0)))return false;
    const FRoguePendingReroll Pending=F.Mode->Progression->GetPendingReroll();
    const int32 Obols=F.Mode->Progression->Obols;
    TestFalse(TEXT("A pending Forge decision blocks keystone departure"),F.Mode->BeginDescentFromPool());
    TestTrue(TEXT("The rejected departure leaves the player in preparation without a fade"),F.Mode->Phase==ERoguePhase::Preparation&&!F.Mode->IsDescentPoolDeparturePending());
    TestEqual(TEXT("Blocked departure cannot charge currency"),F.Mode->Progression->Obols,Obols);
    TestEqual(TEXT("Blocked departure preserves the actual pending Forge transaction"),F.Mode->Progression->GetPendingReroll().TransactionId,Pending.TransactionId);
    TestTrue(TEXT("The blocked paid decision can still be resolved through the normal public Forge API"),
        F.Mode->Progression->ResolveReroll(Pending.TransactionId,false));
    TestEqual(TEXT("Resolving the waiting proposal does not pay its charge again"),F.Mode->Progression->Obols,Obols);
    F.Mode->CloseSanctuaryMenu();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLobbyServiceFlowTest,"ProjectRogue.Lobby.LiveServicesAndKeystoneDestinationTransaction",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLobbyServiceFlowTest::RunTest(const FString& Parameters)
{
    FKeystoneFixture F;const bool Initialized=F.Initialize();
    if(!TestTrue(TEXT("Isolated live service world with saved lobby actors: ")+F.InitializationError,Initialized))return false;
    auto* Mode=F.Mode;auto* Hero=F.Hero;
    TestFalse(TEXT("Service review cannot write player progress"),Mode->Progression->IsPersistentProfile());
    for(int32 Index=1;Index<RogueLobbyLayout::StationCount;++Index)
    {
        Mode->SanctuaryFocus=INDEX_NONE;Hero->SetActorLocation(ARogueLobbyProp::ServiceApproach(Mode,Index));Mode->RefreshInteractionFocus();
        FRogueInteractionPrompt Prompt;
        if(!TestTrue(TEXT("Every preparation service remains reachable"),Mode->GetFocusedInteraction(Prompt)))return false;
        TestEqual(TEXT("The physical station retains its stable identity"),Prompt.TargetId,FName(RogueLobbyLayout::Stations()[Index].Id));
        if(Index==3)TestEqual(TEXT("The bonfire opens the established Campfire"),Prompt.ObjectName,FString(TEXT("Campfire")));
        if(Index==8)TestEqual(TEXT("The existing journal is reached through achievements"),Prompt.Action,FString(TEXT("View achievements")));
        Mode->InteractSanctuary();TestTrue(TEXT("The shared service route still opens a menu"),Mode->bSanctuaryMenuOpen);
        TestFalse(TEXT("Open menus suppress the world interaction row"),Mode->GetFocusedInteraction(Prompt));
        Mode->CloseSanctuaryMenu();
    }
    Hero->SetActorLocation(ARogueLobbyProp::ServiceApproach(Mode,0));Mode->Tick(0.f);
    TestFalse(TEXT("Keystone proximity never opens the destination menu"),Mode->bSanctuaryMenuOpen);
    const FName PreviousMap=Mode->SelectedMapId;const int32 PreviousObols=Mode->Progression->Obols;
    Mode->InteractSanctuary();
    TestTrue(TEXT("Interacting with the keystone opens Destinations while retaining preparation"),Mode->bSanctuaryMenuOpen&&Mode->IsPoolDestinationSession()&&Mode->Phase==ERoguePhase::Preparation);
    TestEqual(TEXT("Opening Destinations consumes no resources"),Mode->Progression->Obols,PreviousObols);
    TestFalse(TEXT("A newly opened menu cannot inherit the activation that opened it"),Mode->BeginDescentFromPool());
    Mode->Tick(0.f);
    TestFalse(TEXT("A locked chapter cannot replace the runnable destination"),Mode->SelectExpedition(RogueMaps::Dunes()));
    TestTrue(TEXT("Real victory unlocks the second destination"),Mode->Progression->RecordExpeditionVictory(RogueMaps::Shores()));
    TestTrue(TEXT("An unlocked chapter may be previewed through the existing route"),Mode->SelectExpedition(RogueMaps::Dunes()));
    Mode->CloseSanctuaryMenu();
    TestEqual(TEXT("Cancelling restores the previously committed destination"),Mode->SelectedMapId,PreviousMap);
    Mode->Tick(0.f);TestFalse(TEXT("Cancelling beside the keystone does not immediately reopen"),Mode->bSanctuaryMenuOpen);
    Mode->InteractSanctuary();Mode->Tick(0.f);
    TestTrue(TEXT("A fresh deliberate interaction opens another destination session"),Mode->bSanctuaryMenuOpen&&Mode->IsPoolDestinationSession());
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
