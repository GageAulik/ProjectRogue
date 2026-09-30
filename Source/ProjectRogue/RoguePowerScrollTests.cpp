#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePowerScrolls.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "RogueExpedition.h"
#include "RogueWaterTerrain.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RoguePowerScrollTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->MaximumEnemies=0;Mode->LootChance=Mode->EliteLootChance=0;
        Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=0;
        return Mode->PowerScrolls&&Mode->PowerScrolls->GetRecordCount()==6;
    }
    void GoTo(FVector Position)
    {Hero->SetActorLocation(Position);Arena->RefreshStreaming(Position,true);Mode->PowerScrolls->RefreshPresentation();}
    ~FWorld()
    {if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerScrollExplorationTest,"ProjectRogue.PowerScrolls.TwoInitialDestinationsAndSixRewardBudget",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerScrollExplorationTest::RunTest(const FString& Parameters)
{
    RoguePowerScrollTests::FWorld F;if(!TestTrue(TEXT("Isolated scroll world"),F.Initialize()))return false;
    auto* Ledger=F.Mode->PowerScrolls.Get();
    TestFalse(TEXT("Scroll verification cannot write the player's profile"),F.Mode->Progression->IsPersistentProfile());
    for(int32 Seed:{714,1897,52,1093,-40291})
    {
        F.Mode->RunSeed=Seed;F.Hero->SetActorLocation(FVector::ZeroVector);F.Arena->SetSanctuary(false);Ledger->StartRun();
        TestEqual(TEXT("Every run owns precisely six reward records"),Ledger->GetRecordCount(),6);
        TestEqual(TEXT("No opportunity is an automatic grant"),Ledger->GetCollectedCount(),0);
        TestEqual(TEXT("All six opportunities remain available to earn"),Ledger->GetRemainingOpportunityCount(),6);
        TArray<FRoguePowerScrollMarker> Markers;Ledger->GetMarkers(Markers);
        TestEqual(TEXT("Only the two exploration scrolls are revealed initially"),Markers.Num(),2);
        TestEqual(TEXT("Far destinations require no pickup actors at spawn"),Ledger->GetActiveActorCount(),0);
        TSet<int64> Ids;
        for(int32 I=0;I<2;++I)
        {
            const int64 Id=Ledger->GetExplorationRewardId(I);Ids.Add(Id);
            TestTrue(TEXT("Exploration reward starts available"),Ledger->IsAvailable(Id));
            const float Distance=FVector::Dist2D(F.Hero->GetActorLocation(),Ledger->GetLocalPosition(Id));
            TestTrue(TEXT("Exploration destination is separate from spawn"),Distance>=12287.f);
            const float Seconds=Distance/F.Hero->GetEffectiveMoveSpeed();
            // Destinations stay fixed. A 25% walking reduction increases travel
            // time by one third, from the previous 30–60s to 40–80s envelope.
            TestTrue(TEXT("Unmoved exploration goals use the slower effective walking envelope"),Seconds>=40.f&&Seconds<=80.f);
            TArray<FVector> Route;
            TestTrue(TEXT("Every destination has its explicit reserved-lane route"),Ledger->GetExplorationRoute(I,Route)&&Route.Num()>=9);
            for(int32 Segment=1;Segment<Route.Num();++Segment)
                TestTrue(TEXT("The real walk route respects water and its bridges"),Ledger->IsGroundSegmentClear(Route[Segment-1],Route[Segment]));
        }
        for(int32 I=0;I<4;++I)
        {const int64 Id=Ledger->GetEncounterRewardId(I);Ids.Add(Id);TestFalse(TEXT("Unbeaten encounters have no ground reward"),Ledger->IsAvailable(Id));}
        TestEqual(TEXT("All six rewards have distinct stable identities"),Ids.Num(),6);
        TestTrue(TEXT("The two exploration goals lie in different sectors"),FVector::DotProduct(Ledger->GetLocalPosition(Ledger->GetExplorationRewardId(0)).GetSafeNormal2D(),
            Ledger->GetLocalPosition(Ledger->GetExplorationRewardId(1)).GetSafeNormal2D())<=.01);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerScrollReservationTest,"ProjectRogue.PowerScrolls.ReservationCancelSingleConsumptionAndNoMagnet",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerScrollReservationTest::RunTest(const FString& Parameters)
{
    RoguePowerScrollTests::FWorld F;if(!TestTrue(TEXT("Isolated scroll collection world"),F.Initialize()))return false;
    auto* Ledger=F.Mode->PowerScrolls.Get();const int64 Id=Ledger->GetExplorationRewardId(0);
    F.GoTo(Ledger->GetLocalPosition(Id)+FVector(300,0,0));
    auto* Pickup=Ledger->GetActor(Id);if(!TestNotNull(TEXT("Approaching creates the actual Power Scroll"),Pickup))return false;
    TestTrue(TEXT("The new pickup kind is appended without changing old saved enumerators"),uint8(ERoguePickupKind::Obol)==5&&uint8(Pickup->Kind)==6&&Pickup->PowerScrollRecordId==Id);
    TestFalse(TEXT("An off-screen marker does not permit remote collection"),Ledger->Reserve(Id,Pickup));
    Pickup->AttractGlobally();F.Mode->Expedition->ActivateMagnet();
    TestFalse(TEXT("Global gathering leaves the scroll in place"),Pickup->IsAttracted()||Pickup->IsGloballyAttracted());
    F.Hero->SetActorLocation(Pickup->GetActorLocation());
    auto* Impostor=F.World->SpawnActor<ARoguePickup>(F.Hero->GetActorLocation(),FRotator::ZeroRotator);Impostor->InitializePowerScroll(Id);
    TestFalse(TEXT("A second actor cannot claim the record"),Ledger->Reserve(Id,Impostor));Impostor->Destroy();
    F.Mode->Phase=ERoguePhase::Paused;TestFalse(TEXT("Paused collection is inactive"),Ledger->Reserve(Id,Pickup));F.Mode->Phase=ERoguePhase::Playing;
    F.Mode->bVictoryPending=true;TestFalse(TEXT("Victory collection cannot spend a scroll"),Ledger->Reserve(Id,Pickup));F.Mode->bVictoryPending=false;
    TestTrue(TEXT("Entering range reserves one reward"),Ledger->Reserve(Id,Pickup));
    TestFalse(TEXT("A reserved reward cannot be collected twice"),Ledger->Reserve(Id,Pickup));
    TestFalse(TEXT("Opening the draft is not consuming it"),Ledger->IsConsumed(Id));
    TestEqual(TEXT("Reservation does not increase the completed count"),Ledger->GetCollectedCount(),0);
    TestTrue(TEXT("Closing the draft releases its unspent reward"),Ledger->Cancel(Id));
    TestFalse(TEXT("Closing does not immediately reopen beneath the player"),Ledger->Reserve(Id,Pickup));
    F.Hero->SetActorLocation(Pickup->GetActorLocation()+FVector(120,0,0));Ledger->RefreshPresentation();
    F.Hero->SetActorLocation(Pickup->GetActorLocation());TestTrue(TEXT("Returning can reopen the same reward"),Ledger->Reserve(Id,Pickup));
    TestTrue(TEXT("Successful selection commits exactly once"),Ledger->Commit(Id));
    TestFalse(TEXT("Duplicate selection cannot consume a second reward"),Ledger->Commit(Id));
    TestTrue(TEXT("Consumed presentation is explicitly marked and destroyed"),Pickup->IsConsumed()&&Pickup->IsActorBeingDestroyed());
    TestEqual(TEXT("Exactly one opportunity is consumed"),Ledger->GetCollectedCount(),1);
    TArray<FRoguePowerScrollMarker> Markers;Ledger->GetMarkers(Markers);
    TestEqual(TEXT("The collected destination marker disappears"),Markers.Num(),1);
    TestFalse(TEXT("Consumed rewards cannot reopen"),Ledger->Reserve(Id,Pickup));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerScrollPersistenceTest,"ProjectRogue.PowerScrolls.EliteDropRetryStreamingRebaseAndRestart",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerScrollPersistenceTest::RunTest(const FString& Parameters)
{
    RoguePowerScrollTests::FWorld F;if(!TestTrue(TEXT("Isolated scroll persistence world"),F.Initialize()))return false;
    auto* Ledger=F.Mode->PowerScrolls.Get();
    TestFalse(TEXT("A fifth encounter cannot create another reward"),Ledger->AwardEncounterReward(4,FVector::ZeroVector));
    const int64 Id=Ledger->GetEncounterRewardId(0);
    const FVector Distant(12288,0,0);
    TestTrue(TEXT("A designated defeat records its guaranteed award"),Ledger->AwardEncounterReward(0,Distant));
    TestTrue(TEXT("Defeat is resolved even while distant placement waits"),Ledger->IsEncounterDefeated(0));
    TestFalse(TEXT("Unloaded ground is not mistaken for validated placement"),Ledger->IsAvailable(Id));
    TArray<FRoguePowerScrollMarker> Markers;Ledger->GetMarkers(Markers);
    TestEqual(TEXT("Pending placement retains its direction alongside exploration"),Markers.Num(),3);
    F.GoTo(Distant+FVector(200,0,0));
    TestTrue(TEXT("Approaching actual streamed ground retries placement"),Ledger->IsAvailable(Id));
    auto* First=Ledger->GetActor(Id);if(!TestNotNull(TEXT("A retried reward materializes"),First))return false;
    const FVector Logical=Ledger->GetLogicalPosition(Id);
    TestTrue(TEXT("Ground reward has player clearance"),ARogueArena::IsPositionClear(First->GetActorLocation(),URoguePowerScrolls::GroundRadius,F.Mode));
    TestTrue(TEXT("Repeated death callback is acknowledged without a new reward"),Ledger->AwardEncounterReward(0,Distant+FVector(700,500,0)));
    TestTrue(TEXT("Repeated death cannot relocate the existing scroll"),Ledger->GetLogicalPosition(Id).Equals(Logical));
    First->Destroy();Ledger->RefreshPresentation();
    TestNotNull(TEXT("Unexpected actor loss recreates the same unconsumed reward"),Ledger->GetActor(Id));
    F.Hero->SetActorLocation(FVector(100000,0,0));Ledger->RefreshPresentation();
    TestNull(TEXT("Distant presentation unloads"),Ledger->GetActor(Id));
    F.Arena->RebaseIfNeeded();Ledger->RefreshPresentation();
    TestTrue(TEXT("Manual rebasing preserves the logical destination"),Ledger->GetLogicalPosition(Id).Equals(Logical));
    const FVector ArenaOffset(double(F.Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,double(F.Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0);
    TestTrue(TEXT("Marker resolves into the new local world"),Ledger->GetLocalPosition(Id).Equals(Logical-ArenaOffset,.01));
    F.GoTo(Ledger->GetLocalPosition(Id)+FVector(200,0,0));
    TestNotNull(TEXT("Returning after rebase recreates the reward"),Ledger->GetActor(Id));
    const FVector Shift(-3000,2100,0);
    for(TActorIterator<AActor> It(F.World);It;++It)if(*It!=F.Arena&&!It->IsActorBeingDestroyed())It->ApplyWorldOffset(Shift,true);
    TestTrue(TEXT("A true engine origin shift preserves the same logical identity and position"),Ledger->GetLogicalPosition(Id).Equals(Logical));
    TestTrue(TEXT("A true engine origin shift moves the marker by the same local offset"),Ledger->GetLocalPosition(Id).Equals(Logical-ArenaOffset+Shift,.01));
    F.Mode->EndRun(false);F.Mode->ReturnToPreparation();F.Mode->StartRun();
    TestEqual(TEXT("A fresh run has a fresh six-reward budget"),Ledger->GetRecordCount(),6);
    TestEqual(TEXT("New run resets every designated encounter"),Ledger->GetDefeatedEncounterCount(),0);
    TestTrue(TEXT("Stale IDs cannot alias new-run rewards"),Ledger->GetExplorationRewardId(0)>Id&&!Ledger->IsAvailable(Id)&&!Ledger->IsConsumed(Id));
    TestFalse(TEXT("Old collection input is rejected"),Ledger->Commit(Id));
    return true;
}
#endif
