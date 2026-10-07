#if WITH_DEV_AUTOMATION_TESTS
#include "RogueCausewaySchedule.h"
#include "RogueCausewayWorld.h"
#include "RoguePassageBalance.h"
#include "RogueMaps.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RoguePursuit.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayPressurePolicyTest,"ProjectRogue.Causeway.Pressure.SmoothDemandHealthAndScarcity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayPressurePolicyTest::RunTest(const FString&)
{
    using namespace RogueCausewaySchedule;
    for(int32 Second=0;Second<1799;++Second)
    {
        const float D=Density(Second),NextD=Density(Second+1);
        const float Rate=Group(Second)/Interval(Second),NextRate=Group(Second+1)/Interval(Second+1);
        TestTrue(TEXT("Ordinary capacity increases smoothly without clock-boundary steps"),NextD>=D&&NextD-D<.012f);
        TestTrue(TEXT("Requested bodies per second increases smoothly across group boundaries"),NextRate>=Rate-.001f&&NextRate-Rate<.19f);
        const float Ratio=PreviousInterval(Second)/Interval(Second);
        TestTrue(TEXT("Scarce ordinary drops capture at least the added requested throughput"),RewardDensity(Second)>=PreviousDensity(Second)*Ratio-.0001f);
    }
    TestTrue(TEXT("Middle passage requests fifty percent more delivery with nearer approaches"),FMath::IsNearlyEqual(PreviousInterval(900)/Interval(900),1.5f));
    TestTrue(TEXT("Last ten minutes request three times their previous ambient delivery"),FMath::IsNearlyEqual(PreviousInterval(1200)/Interval(1200),3.f));
    TestTrue(TEXT("Final five minutes exceed the Dunes late ordinary capacity"),Density(1500)>RogueMaps::Density(1140)*RogueMaps::DunesLateDensityMultiplier(1140));
    TestEqual(TEXT("Boss arrival restores the existing support capacity"),Density(BossTime),1.f);
    for(float P:{0.f,.25f,.5f,.75f,1.f})
    {
        const float OldCauseway=1.f+1.2f*FMath::Pow(P,1.5f);
        TestTrue(TEXT("New Causeway durability is a separate zero-to-twenty-percent health factor"),FMath::IsNearlyEqual(
            RoguePassageBalance::HealthGrowth(RogueMaps::Causeway(),P),OldCauseway*(1.f+.2f*P*P*(3.f-2.f*P)),.0001f));
        TestTrue(TEXT("Dunes retains its health curve"),FMath::IsNearlyEqual(RoguePassageBalance::HealthGrowth(RogueMaps::Dunes(),P),1.f+.85f*FMath::Pow(P,1.5f)));
        TestTrue(TEXT("Shores retains its health curve"),FMath::IsNearlyEqual(RoguePassageBalance::HealthGrowth(RogueMaps::Shores(),P),1.f+.6f*FMath::Pow(P,1.5f)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayPressureTest,"ProjectRogue.Causeway.Pressure.OffscreenFullDeckPlacementAndBoundedDelivery",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayPressureTest::RunTest(const FString&)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated Causeway pressure world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* M=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    if(!M||!Hero)return false;
    M->Hero=Hero;M->Progression=URogueProgression::CreateTransientProfile(GI);
    M->Progression->RecordExpeditionVictory(RogueMaps::Dunes());M->SelectExpedition(RogueMaps::Causeway());M->StartRun();
    ARogueArena* Arena=nullptr;for(TActorIterator<ARogueArena> It(World);It;++It)if(!It->IsActorBeingDestroyed()){Arena=*It;break;}
    if(!TestNotNull(TEXT("Production Causeway terrain"),Arena))return false;
    const auto Clear=[&]()
    {const auto Copy=M->Enemies;for(ARogueEnemy* E:Copy)if(IsValid(E))E->Destroy();M->Enemies.Reset();M->DunesLateRewardFactors.Reset();M->InvalidateEnemySeparation();};
    M->RunTime=1650.f;
    for(float Width:{1030.f,1500.f,2184.f})for(const FVector LogicalHero:{FVector(6000,0,0),FVector(6000,850,0),FVector(2300,700,0),FVector(104448,1320,0)})
    {
        Clear();M->RunRandom.Initialize(731);Hero->Camera->SetOrthoWidth(Width);
        Hero->SetActorLocation(Arena->ToLocalPosition(LogicalHero));Arena->RebaseIfNeeded();Arena->RefreshStreaming(Hero->GetActorLocation(),true);
        int32 RailBand=0;TSet<int32> Quadrants;
        for(int32 I=0;I<96;++I)
        {
            auto* E=M->SpawnEnemy(ARogueEnemy::OathboundHopliteKind+I%6);
            if(!TestNotNull(TEXT("Ambient body finds a legal offscreen arrival at every reviewed position/zoom"),E))return false;
            const FVector P=Arena->ToLogicalPosition(E->GetActorLocation());
            const float Padding=FMath::Max(180.f,M->EnemyArchetypes[E->Kind].SpriteWidth*1.25f);
            TestTrue(TEXT("Whole elevated body begins outside the projected viewport"),FRoguePursuit::IsOutsideView(Hero,E->GetActorLocation(),Padding));
            TestTrue(TEXT("Arrival retains real body clearance from floor edges and gaps"),RogueCausewayWorld::IsWalkable(P,E->CollisionRadius+6.f));
            TestTrue(TEXT("Arrival stays clear of actual terrain collision"),ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,M));
            TArray<FVector> Route;RogueCausewayWorld::Route(P,LogicalHero,Route,E->CollisionRadius);
            for(int32 J=1;J<Route.Num();++J)TestTrue(TEXT("Arrival has a continuous radius-aware ground route"),RogueCausewayWorld::IsSegmentClear(Route[J-1],Route[J],E->CollisionRadius));
            RailBand+=RogueCausewayWorld::HalfWidthAt(P.X)-FMath::Abs(P.Y)-E->CollisionRadius<=140.f?1:0;
            const FVector D=P-LogicalHero;Quadrants.Add((D.X>=0?1:0)+(D.Y>=0?2:0));
        }
        TestTrue(TEXT("Spawn distribution reaches legal rail bands"),RailBand>=4);
        if(LogicalHero.Y==0)TestTrue(TEXT("Center-deck arrivals approach through every available quadrant"),Quadrants.Num()==4);
    }
    Clear();Hero->Camera->SetOrthoWidth(1500.f);Hero->SetActorLocation(Arena->ToLocalPosition(FVector(6000,0,0)));
    M->RunTime=0;M->SpawnCountdown=0;M->TickEncounterDirector(30.f);
    TestEqual(TEXT("A hitch emits one bounded ambient group"),M->GetOrdinaryEnemyPopulationCount(),1);
    M->TickEncounterDirector(.0001f);TestEqual(TEXT("A hitch does not queue missed waves"),M->GetOrdinaryEnemyPopulationCount(),1);
    Clear();M->RunTime=1500.f;M->RunDifficulty.OrdinarySpawnRateMultiplier=1.f;
    TestEqual(TEXT("Rank-zero final ordinary capacity is delivered by the real mode"),M->GetEnemyPopulationLimit(),1620);
    M->bCausewayPressureEnabled=false;TestEqual(TEXT("The paired audit can restore the old population policy"),M->GetEnemyPopulationLimit(),648);
    M->bCausewayPressureEnabled=true;
    return true;
}
#endif
