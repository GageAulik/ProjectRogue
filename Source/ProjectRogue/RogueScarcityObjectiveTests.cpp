#if WITH_DEV_AUTOMATION_TESTS
#include "RogueExpedition.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePowerScrolls.h"
#include "RoguePowerScrollMarkerMotion.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueScarcityTests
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
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->MaximumEnemies=0;Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=0;
        return Mode->Expedition&&Mode->PowerScrolls;
    }
    void GoTo(FVector Position)
    {Hero->SetActorLocation(Position);Arena->RefreshStreaming(Position,true);Mode->Expedition->RefreshPresentation();}
    ~FWorld()
    {if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityPlacementTest,"ProjectRogue.Scarcity.ObjectiveReachableInitialDestination",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityPlacementTest::RunTest(const FString& Parameters)
{
    RogueScarcityTests::FWorld F;if(!TestTrue(TEXT("Isolated objective world"),F.Initialize()))return false;
    auto* E=F.Mode->Expedition.Get();
    TestFalse(TEXT("Validation cannot save to the player profile"),F.Mode->Progression->IsPersistentProfile());
    for(int32 Seed:{714,1897,52,1093,-40291})
    {
        F.Hero->SetActorLocation(FVector::ZeroVector);F.Mode->RunSeed=Seed;F.Arena->SetSanctuary(false);
        E->Reset();F.Mode->PowerScrolls->StartRun();E->StartScarcityObjective();
        FVector Marker;TestTrue(TEXT("One objective is available and marked from run start"),E->GetScarcityMarker(Marker));
        TestFalse(TEXT("Starting a run never automatically claims the objective"),E->IsScarcityObjectiveClaimed());
        TestNull(TEXT("A far objective uses a ledger without a distant actor"),E->GetScarcityObjectiveActor());
        TestTrue(TEXT("Destination is away from spawn"),Marker.Size2D()>=6.f*ARogueArena::ChunkSize-1.f);
        TArray<FVector> Route;TestTrue(TEXT("There is a full verified route from spawn"),E->GetScarcityRoute(Route)&&Route.Num()>=7);
        for(int32 I=1;I<Route.Num();++I)TestTrue(TEXT("Every route segment respects actual land and bridges"),F.Mode->PowerScrolls->IsGroundSegmentClear(Route[I-1],Route[I]));
        for(int32 I=0;I<2;++I)TestTrue(TEXT("The objective is distinct from each exploration scroll"),FVector::Dist2D(Marker,F.Mode->PowerScrolls->GetLocalPosition(F.Mode->PowerScrolls->GetExplorationRewardId(I)))>=2.f*ARogueArena::ChunkSize);
        TestEqual(TEXT("Power Scroll reward budget remains six"),F.Mode->PowerScrolls->GetRecordCount(),6);
        TestEqual(TEXT("Objective does not grant or spend a scroll"),F.Mode->PowerScrolls->GetCollectedCount(),0);
        const FVector Before=E->GetScarcityObjectiveLogicalPosition();E->StartScarcityObjective();
        TestTrue(TEXT("Repeated initialization cannot move or recreate the reward"),E->GetScarcityObjectiveLogicalPosition().Equals(Before));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityRewardsTest,"ProjectRogue.Scarcity.ObjectiveChoicesFractionalHealingAndPause",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityRewardsTest::RunTest(const FString& Parameters)
{
    RogueScarcityTests::FWorld F;if(!TestTrue(TEXT("Isolated reward world"),F.Initialize()))return false;
    auto* E=F.Mode->Expedition.Get();F.GoTo(E->GetScarcityObjectivePosition());
    auto* Site=E->GetScarcityObjectiveActor();if(!TestNotNull(TEXT("Approaching streams the spring"),Site))return false;
    TestEqual(TEXT("Spring enum is appended without changing existing identities"),int32(ERogueWorldSite::AmbrosialSpring),8);
    TestEqual(TEXT("Displayed interaction targets the spring"),E->GetFocusedSite(),Site);
    E->Interact();const auto Choices=E->GetChoices();
    TestEqual(TEXT("Spring offers exactly two choices"),Choices.Num(),2);
    TestTrue(TEXT("Reward wording exposes the regeneration rate and unchanged current Life"),Choices.Num()==2&&Choices[0].Description.Contains(TEXT("+1 Life"))&&Choices[1].CostText.Contains(TEXT("Current Life stays the same")));
    E->Cancel();TestFalse(TEXT("Leaving without choosing preserves the reward"),E->IsScarcityObjectiveClaimed());
    F.Hero->Health=F.Hero->Stats.MaxHealth*.25f;const float Before=F.Hero->Health,MaxBefore=F.Hero->Stats.MaxHealth;
    E->Interact();E->Choose(0);
    TestEqual(TEXT("The regeneration choice does not grant immediate Life"),F.Hero->Health,Before);
    TestEqual(TEXT("The regeneration choice does not increase capacity"),F.Hero->Stats.MaxHealth,MaxBefore);
    TestEqual(TEXT("Only the chosen gift is recorded"),E->GetScarcityObjectiveChoice(),0);
    FVector Marker;TestFalse(TEXT("Claimed objective marker is removed"),E->GetScarcityMarker(Marker));
    E->Choose(1);TestEqual(TEXT("A duplicate callback cannot grant the other gift"),E->GetScarcityObjectiveChoice(),0);
    E->StartScarcityObjective();TestTrue(TEXT("Repeated start cannot clear a claim"),E->IsScarcityObjectiveClaimed());
    for(int32 Frame=0;Frame<600;++Frame)E->Tick(1.f/60.f);
    TestTrue(TEXT("Fractional frame contributions produce exactly ten Life over ten seconds"),FMath::IsNearlyEqual(F.Hero->Health,Before+10.f,.01f));
    const float Paused=F.Hero->Health;F.Mode->Phase=ERoguePhase::Paused;E->Tick(100.f);
    TestEqual(TEXT("Paused time does not regenerate"),F.Hero->Health,Paused);
    F.Mode->Phase=ERoguePhase::Interacting;E->Tick(100.f);TestEqual(TEXT("Menu time does not regenerate"),F.Hero->Health,Paused);
    F.Mode->Phase=ERoguePhase::Playing;F.Hero->Health=Before;for(int32 Frame=0;Frame<1200;++Frame)E->Tick(1.f/120.f);
    TestTrue(TEXT("Regeneration is independent of frame rate"),FMath::IsNearlyEqual(F.Hero->Health,Before+10.f,.01f));
    TestEqual(TEXT("The gift still consumed no Power Scroll"),F.Mode->PowerScrolls->GetCollectedCount(),0);
    F.Mode->EndRun(false);F.Mode->ReturnToPreparation();F.Mode->StartRun();
    TestFalse(TEXT("A new run clears the gift and claim"),E->IsScarcityObjectiveClaimed());
    F.GoTo(E->GetScarcityObjectivePosition());F.Hero->Health=F.Hero->Stats.MaxHealth*.3f;
    const float CapacityLife=F.Hero->Health,CapacityBefore=F.Hero->Stats.MaxHealth;
    E->Interact();E->Choose(1);
    TestTrue(TEXT("Capacity gift adds exactly twenty Maximum Life"),FMath::IsNearlyEqual(F.Hero->Stats.MaxHealth,CapacityBefore+20.f));
    TestEqual(TEXT("Capacity gift leaves fractional current Life unchanged"),F.Hero->Health,CapacityLife);
    F.Hero->RefreshStats();E->Tick(10.f);
    TestEqual(TEXT("Capacity recalculation does not stack or heal"),F.Hero->Health,CapacityLife);
    TestTrue(TEXT("Capacity bonus survives stat rebuild without compounding"),FMath::IsNearlyEqual(F.Hero->Stats.MaxHealth,CapacityBefore+20.f));
    E->Choose(0);TestEqual(TEXT("Repeated selection cannot enable regeneration"),E->GetScarcityObjectiveChoice(),1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityPersistenceTest,"ProjectRogue.Scarcity.ObjectiveStreamingRebaseAndConsumedState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityPersistenceTest::RunTest(const FString& Parameters)
{
    RogueScarcityTests::FWorld F;if(!TestTrue(TEXT("Isolated persistence world"),F.Initialize()))return false;
    auto* E=F.Mode->Expedition.Get();const FVector Logical=E->GetScarcityObjectiveLogicalPosition();
    F.GoTo(E->GetScarcityObjectivePosition());auto* Site=E->GetScarcityObjectiveActor();
    if(!TestNotNull(TEXT("Spring materializes on reachable ground"),Site))return false;
    Site->Destroy();E->RefreshPresentation();TestNotNull(TEXT("Unexpected actor loss recreates unclaimed presentation"),E->GetScarcityObjectiveActor());
    F.Hero->SetActorLocation(FVector(100000,0,0));E->RefreshPresentation();TestNull(TEXT("Distant spring actor unloads"),E->GetScarcityObjectiveActor());
    F.Arena->RebaseIfNeeded();E->RefreshPresentation();
    TestTrue(TEXT("Manual world rebasing preserves objective identity"),E->GetScarcityObjectiveLogicalPosition().Equals(Logical));
    const FVector ArenaOffset(double(F.Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,double(F.Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0);
    TestTrue(TEXT("Manual rebasing updates the marker location"),E->GetScarcityObjectivePosition().Equals(Logical-ArenaOffset,.01));
    F.GoTo(E->GetScarcityObjectivePosition());TestNotNull(TEXT("Returning recreates the spring"),E->GetScarcityObjectiveActor());
    const FVector Shift(-3000,2100,0);
    for(TActorIterator<AActor> It(F.World);It;++It)if(*It!=F.Arena&&!It->IsActorBeingDestroyed())It->ApplyWorldOffset(Shift,true);
    TestTrue(TEXT("Engine rebasing updates marker without changing record"),E->GetScarcityObjectiveLogicalPosition().Equals(Logical)&&E->GetScarcityObjectivePosition().Equals(Logical-ArenaOffset+Shift,.01));
    E->RefreshInteractionFocus();E->Interact();E->Choose(1);TestTrue(TEXT("Rebased objective can be claimed"),E->IsScarcityObjectiveClaimed());
    if(auto* Consumed=E->GetScarcityObjectiveActor())Consumed->Destroy();E->RefreshPresentation();
    TestTrue(TEXT("A reconstructed consumed spring stays consumed"),E->GetScarcityObjectiveActor()&&E->GetScarcityObjectiveActor()->bConsumed);
    E->RefreshInteractionFocus();TestTrue(TEXT("Consumed spring cannot regain focus"),E->GetFocusedSite()!=E->GetScarcityObjectiveActor());
    FVector Marker;TestFalse(TEXT("Reconstruction cannot restore a consumed marker"),E->GetScarcityMarker(Marker));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScarcityMarkerTest,"ProjectRogue.Scarcity.ObjectiveSharesSmoothMarkerLane",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScarcityMarkerTest::RunTest(const FString& Parameters)
{
    FRoguePowerScrollMarkerMotion Motion;const FBox2D View(FVector2D(0,0),FVector2D(1440,900));
    TArray<FRoguePowerScrollMarkerInput> Inputs={{1,FVector2D(3000,450),62},{URogueExpedition::ScarcityMarkerId,FVector2D(3000,450),58}};
    for(int32 I=0;I<30;++I)Motion.Update(Inputs,View,RoguePowerScrollMarkerLayout::HUDReservations(),1.f/60.f);
    TestEqual(TEXT("Scroll and spring keep separate markers even at the same bearing"),Motion.Visuals.Num(),2);
    if(Motion.Visuals.Num()==2)TestTrue(TEXT("Shared edge lane separates the two icons"),FVector2D::Distance(Motion.Visuals[0].Center,Motion.Visuals[1].Center)>65.f);
    Inputs[1].Target=View.GetCenter();for(int32 I=0;I<20;++I)Motion.Update(Inputs,View,{},1.f/60.f);
    TestFalse(TEXT("On-screen spring fades from the edge"),Motion.Visuals.ContainsByPredicate([](const auto& V){return V.Id==URogueExpedition::ScarcityMarkerId;}));
    Inputs.RemoveAt(1);Motion.Update(Inputs,View,{},1.f/60.f);
    TestFalse(TEXT("Claim removes spring motion state"),Motion.States.Contains(URogueExpedition::ScarcityMarkerId));
    TestTrue(TEXT("Removing spring keeps existing scroll identity"),Motion.States.Contains(1));return true;
}
#endif
