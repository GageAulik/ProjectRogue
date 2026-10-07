#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueCausewayWorld.h"
#include "RogueDivinity.h"
#include "RogueEnemy.h"
#include "RogueEnvironmentLayout.h"
#include "RogueExpedition.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueObolLedger.h"
#include "RoguePickup.h"
#include "RoguePowerAscension.h"
#include "RogueMaps.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "RogueCharacterDefinition.h"
#include "RogueMovementBalance.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueCausewayWorldTests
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
        // Unlock rules are tested separately. Use production world paths without
        // modifying a player profile or waiting thirty minutes for the boss.
        Mode->ActiveMapId=TEXT("MourningCauseway");Arena->SetExpeditionMap(Mode->ActiveMapId);Arena->SetSanctuary(false);
        Mode->Expedition->Reset();Mode->Expedition->RefreshPresentation();
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=0;
        return Mode->Expedition&&Mode->PowerScrolls&&Mode->Obols;
    }
    void Visit(FVector Logical)
    {
        Hero->SetActorLocation(Arena->ToLocalPosition(Logical));
        Arena->RefreshStreaming(Hero->GetActorLocation(),true);Mode->Expedition->RefreshPresentation();
    }
    ARogueWorldInteractable* SiteAt(FVector Logical) const
    {
        const FIntPoint Key=RogueCausewayWorld::ChunkFor(Logical);
        for(TActorIterator<ARogueWorldInteractable> It(World);It;++It)
            if(!It->IsActorBeingDestroyed()&&It->SiteId==Key)return *It;
        return nullptr;
    }
    ~FWorld()
    {if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayLayoutTest,"ProjectRogue.Causeway.World.InfiniteFloorLanesGapsAndObjectiveRoutes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayLayoutTest::RunTest(const FString& Parameters)
{
    using namespace RogueCausewayWorld;
    for(double Y:{-500.,0.,500.})
        TestTrue(TEXT("Three usable lanes continue far beyond both former ends"),IsSegmentClear({-250000,Y,0},{250000,Y,0},48));
    for(double X:{-250000.,-104448.,-36864.,AuthoredStart-1.,AuthoredEnd+1.,36864.,104448.,250000.})
    {
        TestTrue(TEXT("Travel remains walkable in both directions"),IsWalkable({X,0,0},48));
        TestTrue(TEXT("Clamping never changes an open longitudinal destination"),ClampToWalkable({X,500,0},48).X==X);
    }
    TestFalse(TEXT("Spectral water is not floor"),IsWalkable({0,1800,0},32));
    TestTrue(TEXT("Movement crosses the former end without an invisible wall"),ResolveSegment({AuthoredEnd-200,0,0},{AuthoredEnd+1000,0,0},48).Equals({AuthoredEnd+1000,0,0},.01));
    for(double X:{-110592.,110592.})TestTrue(TEXT("Both distant chalice courts have broad reachable standing room"),IsWalkable({X,1200,0},80));
    TSet<FIntPoint> Keys;int32 Braziers=0,Alcoves=0,Guardians=0,Shrines=0;
    for(const auto& Site:Sites())
    {
        const FIntPoint Key=ChunkFor(Site.Position);TestFalse(TEXT("Each discovery owns a unique logical identity"),Keys.Contains(Key));Keys.Add(Key);
        Braziers+=Site.Kind==ERogueWorldSite::MemorialBrazier;Alcoves+=Site.Kind==ERogueWorldSite::FuneraryAlcove;
        Guardians+=Site.Kind==ERogueWorldSite::CausewayGuardian;Shrines+=Site.Kind==ERogueWorldSite::Shrine;
        ERogueWorldSite Kind;FVector Relative;
        TestTrue(TEXT("A site's identity reconstructs its exact position"),DescribeSite(Key,Kind,Relative)&&Kind==Site.Kind&&
            (Relative+FVector(double(Key.X)*ChunkSize,double(Key.Y)*ChunkSize,0)).Equals(Site.Position,.01));
        TestTrue(TEXT("Every site has safe standing room"),IsWalkable(Site.Position,80));
    }
    TestEqual(TEXT("Exactly three memorials"),Braziers,3);TestEqual(TEXT("Exactly three alcoves"),Alcoves,3);
    TestEqual(TEXT("Exactly one optional guardian court"),Guardians,1);TestEqual(TEXT("Two reachable ordinary shrines"),Shrines,2);
    ERogueWorldSite AbsentKind;FVector AbsentPosition;
    TestFalse(TEXT("No procedural discoveries beyond finite sites"),DescribeSite({400,-900},AbsentKind,AbsentPosition));
    TArray<FVector> Destinations={{-23040,0,0},{23040,0,0},{-110592,0,0},{110592,0,0},{13824,1080,0}};
    for(const auto& Site:Sites())Destinations.Add(Site.Position);
    for(const FVector From:{FVector(-125000,-500,0),FVector::ZeroVector,FVector(125000,500,0)})for(const FVector To:Destinations)
    {
        TArray<FVector> Points;Route(From,To,Points,48);
        TestTrue(TEXT("Every objective route preserves its signed destination"),!Points.IsEmpty()&&Points[0].Equals(From,.01)&&Points.Last().Equals(To,.01));
        for(int32 I=1;I<Points.Num();++I)TestTrue(TEXT("Every objective route segment stays on the bridge"),IsSegmentClear(Points[I-1],Points[I],48));
    }
    for(const FRect& Gap:Gaps())
    {
        const double X=(Gap.MinX+Gap.MaxX)*.5,Sign=Gap.MinY>0?1.:-1.;
        TestFalse(TEXT("Each visible break is a real gap"),IsWalkable({X,Sign*850,0},0));
        const FVector From(X,Sign*500,0),To(X,Sign*1400,0);
        TestFalse(TEXT("A movement segment cannot cross a parapet gap"),IsSegmentClear(From,To,32));
        const FVector Resolved=ResolveSegment(From,To,32);
        TestTrue(TEXT("A long dash stops at the actual floor edge"),IsWalkable(Resolved,32)&&FMath::Abs(Resolved.Y)<760.);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayTravelBudgetTest,"ProjectRogue.Causeway.World.FractionalBalanceObjectiveRoutesAndTravelBudget",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayTravelBudgetTest::RunTest(const FString& Parameters)
{
    using namespace RogueCausewayWorld;
    RogueCausewayWorldTests::FWorld F;if(!TestTrue(TEXT("Objective traversal has an isolated production world"),F.Initialize()))return false;
    F.Visit(FVector::ZeroVector);F.Mode->PowerScrolls->StartRun();
    F.Mode->Divinity->Reset();F.Mode->Divinity->StartDivineSpark();F.Mode->Expedition->StartScarcityObjective();
    TArray<FVector> Destinations;
    const FVector OriginalSites[]={{-18432,1160,0},{4608,-1160,0},{19968,1160,0},{-12288,-1160,0},
        {9216,1160,0},{16896,-1160,0},{-6144,0,0},{-3072,440,0},{12288,-440,0}};
    TestEqual(TEXT("Moving discoveries preserves their finite count"),Sites().Num(),int32(UE_ARRAY_COUNT(OriginalSites)));
    for(int32 Index=0;Index<Sites().Num();++Index)
    {
        const FVector Actual=Sites()[Index].Position;
        TestTrue(TEXT("Each discovery triples only longitudinal distance and preserves its lateral lane"),
            Actual.Equals({OriginalSites[Index].X*3.,OriginalSites[Index].Y,0},.01));
        Destinations.Add(Actual);
    }
    for(int32 Index=0;Index<2;++Index)
    {
        const auto Id=F.Mode->PowerScrolls->GetExplorationRewardId(Index);
        const FVector Scroll=F.Mode->PowerScrolls->GetLogicalPosition(Id);
        TestTrue(TEXT("Actual exploration records are exactly fifteen chunks away"),Scroll.Equals({Index==0?-23040.:23040.,0,0},.01));
        Destinations.Add(Scroll);
        FVector Spark;TestTrue(TEXT("Each distant chalice retains an active direction marker"),F.Mode->Divinity->GetDivineSparkMarker(Spark,Index));
        TestTrue(TEXT("Actual chalice records triple the previous signed position"),Spark.Equals({Index==0?-110592.:110592.,0,0},.01));
        Destinations.Add(Spark);
    }
    const FVector Spring=F.Mode->Expedition->GetScarcityObjectiveLogicalPosition();
    TestTrue(TEXT("The finite healing objective moves onto its relocated reachable court"),Spring.Equals({13824,1080,0},.01));
    Destinations.Add(Spring);
    TestEqual(TEXT("Fourteen finite exploration objectives are represented"),Destinations.Num(),14);
    TestEqual(TEXT("Exploration placement preserves the six-scroll budget"),F.Mode->PowerScrolls->GetRecordCount(),6);
    const FVector ChampionDeath(200,0,0);
    TestTrue(TEXT("A champion still awards its independent record at its actual death"),F.Mode->PowerScrolls->AwardEncounterReward(0,ChampionDeath));
    TestTrue(TEXT("Champion drops are not distance-multiplied"),F.Mode->PowerScrolls->GetLogicalPosition(F.Mode->PowerScrolls->GetEncounterRewardId(0)).Equals(ChampionDeath,.01));

    const int32 Count=Destinations.Num();TArray<double> Costs;Costs.Init(0.,(Count+1)*(Count+1));
    Destinations.Add(FVector::ZeroVector);
    for(int32 From=0;From<=Count;++From)for(int32 To=0;To<=Count;++To)
    {
        TArray<FVector> Points;Route(Destinations[From],Destinations[To],Points,48);
        TestTrue(TEXT("Production routes keep the exact objective endpoints"),Points[0].Equals(Destinations[From],.01)&&Points.Last().Equals(Destinations[To],.01));
        for(int32 Segment=1;Segment<Points.Num();++Segment)
        {
            TestTrue(TEXT("Every route edge is safe for a real standing radius"),IsSegmentClear(Points[Segment-1],Points[Segment],48));
            Costs[From*(Count+1)+To]+=FVector::Dist2D(Points[Segment-1],Points[Segment]);
        }
    }
    // Exact shortest open tour over the production route graph, beginning at
    // spawn. This measures travel only; no combat or guardian time is invented.
    const int32 Masks=1<<Count;TArray<double> Best;Best.Init(DBL_MAX,Masks*Count);
    for(int32 To=0;To<Count;++To)Best[(1<<To)*Count+To]=Costs[Count*(Count+1)+To];
    for(int32 Mask=1;Mask<Masks;++Mask)for(int32 Last=0;Last<Count;++Last)if(Mask&(1<<Last))
    {
        const double Length=Best[Mask*Count+Last];if(Length==DBL_MAX)continue;
        for(int32 Next=0;Next<Count;++Next)if(!(Mask&(1<<Next)))
        {
            double& Candidate=Best[(Mask|(1<<Next))*Count+Next];
            Candidate=FMath::Min(Candidate,Length+Costs[Last*(Count+1)+Next]);
        }
    }
    double Tour=DBL_MAX;for(int32 Last=0;Last<Count;++Last)Tour=FMath::Min(Tour,Best[(Masks-1)*Count+Last]);
    const double BothChalicesLowerBound=3.*110592.;
    TestTrue(TEXT("Every-objective route includes the unavoidable opposite-chalice span"),Tour>=BothChalicesLowerBound);
    AddInfo(FString::Printf(TEXT("Objective routes: one chalice=110592 units; both-chalice lower bound=%.0f; exact production-route tour through all fourteen objectives=%.3f units. Combat and interactions excluded."),BothChalicesLowerBound,Tour));
    for(const auto* Character:URogueCharacterConfiguration::GetDefinitions())
    {
        const double Ordinary=Character->BaseStats.MoveSpeed*ARogueHero::MovementPacingMultiplier;
        const double High=Ordinary*(1.+RogueMovementBalance::MaximumSustainedBonus);
        const double MaximumWalk=Ordinary*(1.+RogueMovementBalance::MaximumSustainedBonus+RogueMovementBalance::MaximumTemporaryBonus);
        // A deliberately generous bound grants a whole 300-unit blink every
        // minimum recharge on top of continuous maximum-speed movement.
        const double GenerousSpeed=MaximumWalk+300./RogueMovementBalance::MinimumDodgeRecharge;
        const double MinimumSeconds=(BothChalicesLowerBound-300.)/GenerousSpeed;
        TestTrue(TEXT("Even continuous temporary boosts and free maximum-rate dodges cannot collect both chalices inside five minutes"),MinimumSeconds>300.);
        TestTrue(TEXT("The full exploration route fits inside thirty minutes at ordinary uninterrupted walking speed"),Tour/Ordinary<1800.);
        AddInfo(FString::Printf(TEXT("%s travel only: ordinary speed %.3f, high sustained %.3f; first chalice %.2f/%.2f s; all objectives %.2f/%.2f s; generous all-chalice lower bound %.2f s. Remaining ordinary-walk combat allowance before boss %.2f s; feasibility with combat requires human playtesting."),
            *Character->CharacterId.ToString(),Ordinary,High,110592./Ordinary,110592./High,Tour/Ordinary,Tour/High,MinimumSeconds,1800.-Tour/Ordinary));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayStreamingTest,"ProjectRogue.Causeway.World.StreamingCollisionRebaseAndMapIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayStreamingTest::RunTest(const FString& Parameters)
{
    RogueCausewayWorldTests::FWorld F;if(!TestTrue(TEXT("Isolated Causeway world"),F.Initialize()))return false;
    TestFalse(TEXT("World tests cannot save a player profile"),F.Mode->Progression->IsPersistentProfile());
    TestTrue(TEXT("Arena selects the Causeway terrain"),F.Arena->IsCausewayMap()&&!F.Arena->IsAshenDunesMap());
    const uint32 Initial=F.Arena->GetChunkLayoutSignature({0,0});
    TestEqual(TEXT("Streaming uses the existing bounded chunk window"),F.Arena->GetActiveChunkCount(),25);
    const FVector Gap(2300,850,0);
    TestFalse(TEXT("Unloaded gaps already block movement"),ARogueArena::IsPositionClear(Gap,32,F.Mode));
    for(const auto& Site:RogueCausewayWorld::Sites())
    {
        F.Visit(Site.Position);
        TestTrue(TEXT("A streamed discovery remains walkable"),ARogueArena::IsPositionClear(F.Hero->GetActorLocation(),48,F.Mode));
        const auto* Actor=F.SiteAt(Site.Position);
        TestTrue(TEXT("Finite definitions create visible site actors"),Actor&&Actor->Kind==Site.Kind&&Actor->HasVisibleBody());
        if(Actor&&RogueCausewayWorld::IsDiscovery(Site.Kind))
            TestTrue(TEXT("Causeway discoveries use their own measured imported prop art"),Actor->IsUsingImportedBody()&&
                Actor->Art->GetArtTexture()->GetPathName().Contains(TEXT("/MourningCauseway/Props/")));
        if(Actor&&Site.Kind==ERogueWorldSite::MemorialBrazier)
            TestFalse(TEXT("Unlit memorials do not show an activated flame"),Actor->Flame->IsVisible());
        TArray<FIntPoint> Active;F.Arena->GetActiveChunkKeys(Active);
        for(FIntPoint Key:Active)TestTrue(TEXT("Causeway scenery stays within the existing component budget"),F.Arena->GetChunkRenderedPieceCount(Key)<=RogueEnvironmentLayout::MaximumRenderedPieces);
    }
    F.Visit({2300,0,0});TestFalse(TEXT("Loaded gaps have the same collision"),ARogueArena::IsPositionClear(Gap,32,F.Mode));
    const FVector AtEdge=ARogueArena::ResolveMovement({2300,500,0},{2300,1800,0},32,F.Mode);
    TestTrue(TEXT("Production movement cannot leave the deck"),ARogueArena::IsPositionClear(AtEdge,32,F.Mode)&&AtEdge.Y<760);
    F.Visit(FVector::ZeroVector);TestEqual(TEXT("Streaming reconstructs the same logical layout"),F.Arena->GetChunkLayoutSignature({0,0}),Initial);
    TMap<FIntPoint,uint32> DistantSignatures;
    const int32 RebaseBefore=F.Arena->RebaseCount;
    // The relocated eastern shrine now owns the 36864 court's center chunk.
    // Sample un-authored modular courts when asserting that scenery adds no sites.
    for(double X:{43008.,104448.,250000.,-43008.,-104448.,-250000.,104448.,-104448.})
    {
        const FVector Logical(X,0,0);F.Visit(Logical);F.Arena->RebaseIfNeeded();F.Visit(Logical);
        const FIntPoint Key=RogueCausewayWorld::ChunkFor(Logical);const uint32 Signature=F.Arena->GetChunkLayoutSignature(Key);
        ERogueWorldSite UnexpectedKind;FVector UnexpectedPosition;
        TestFalse(TEXT("Modular streaming samples have no authored site identity"),RogueCausewayWorld::DescribeSite(Key,UnexpectedKind,UnexpectedPosition));
        if(const uint32* Existing=DistantSignatures.Find(Key))TestEqual(TEXT("Far revisits restore deterministic logical scenery"),Signature,*Existing);
        else DistantSignatures.Add(Key,Signature);
        TestEqual(TEXT("Infinite travel retains exactly the bounded streaming window"),F.Arena->GetActiveChunkCount(),25);
        TestTrue(TEXT("Far movement and routine rebasing preserve the logical player position"),F.Arena->ToLogicalPosition(F.Hero->GetActorLocation()).Equals(Logical,.01));
        TestTrue(TEXT("Far collision agrees with the streamed bridge"),ARogueArena::IsPositionClear(F.Hero->GetActorLocation(),48,F.Mode));
        TArray<FIntPoint> Active;F.Arena->GetActiveChunkKeys(Active);
        for(FIntPoint K:Active)TestTrue(TEXT("Far scenery remains within its component budget"),F.Arena->GetChunkRenderedPieceCount(K)<=RogueEnvironmentLayout::MaximumRenderedPieces);
        TestNull(TEXT("Modular courts never mint discovery actors"),F.SiteAt(Logical));
    }
    TestTrue(TEXT("Ordinary distant traversal repeatedly shifts the local origin"),F.Arena->RebaseCount>=RebaseBefore+4);
    F.Visit(FVector::ZeroVector);
    TestEqual(TEXT("Rebasing does not reseed the deck"),F.Arena->GetChunkLayoutSignature({0,0}),Initial);
    TestTrue(TEXT("Logical and local positions remain reversible"),F.Arena->ToLogicalPosition(F.Hero->GetActorLocation()).Equals(FVector::ZeroVector,.01));
    TestFalse(TEXT("Rebased gaps still block"),ARogueArena::IsPositionClear(F.Arena->ToLocalPosition(Gap),32,F.Mode));
    for(const auto& Site:RogueCausewayWorld::Sites())
    {
        F.Visit(Site.Position);const auto* Actor=F.SiteAt(Site.Position);
        TestTrue(TEXT("Rebased discovery art uses the same logical position"),Actor&&Actor->GetActorLocation().Equals(F.Arena->ToLocalPosition(Site.Position),.01));
        TArray<FRogueMinimapMarker> Markers;F.Mode->Expedition->QueryMinimap(F.Hero->GetActorLocation(),200,Markers);
        TestTrue(TEXT("Nearby side-alcove minimap markers survive centered chunk boundaries and rebase"),Markers.ContainsByPredicate([&](const FRogueMinimapMarker& M)
            {return M.WorldPosition.Equals(F.Hero->GetActorLocation(),.01)&&M.Kind!=ERogueMinimapKind::Experience;}));
    }
    F.Arena->SetExpeditionMap(TEXT("AshenDunes"));F.Arena->SetSanctuary(false);
    TestTrue(TEXT("Dunes remains a separate terrain branch"),F.Arena->IsAshenDunesMap()&&!F.Arena->IsCausewayMap());
    F.Arena->SetExpeditionMap(TEXT("ShoresOfStyx"));F.Arena->SetSanctuary(false);
    ERogueWorldSite Kind;FVector Relative;
    TestTrue(TEXT("Shores retains its original starting reliquary"),F.Mode->Expedition->DescribeCurrentSite({0,0},Kind,Relative)&&Kind==ERogueWorldSite::Treasure);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayDiscoveriesTest,"ProjectRogue.Causeway.World.FiniteDiscoveryLedgerGuardianAndSpring",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayDiscoveriesTest::RunTest(const FString& Parameters)
{
    RogueCausewayWorldTests::FWorld F;if(!TestTrue(TEXT("Isolated Causeway discoveries"),F.Initialize()))return false;
    auto* E=F.Mode->Expedition.Get();const int32 Scrolls=F.Mode->PowerScrolls->GetRecordCount();const float Life=F.Hero->Health;
    const int64 InitialObols=F.Mode->Obols->GetOutstandingAmount(),InitialXP=E->GetOutstandingExperience();
    for(const auto& Site:RogueCausewayWorld::Sites())if(Site.Kind==ERogueWorldSite::MemorialBrazier||Site.Kind==ERogueWorldSite::FuneraryAlcove)
    {
        F.Visit(Site.Position);E->Interact();const auto Choices=E->GetChoices();
        TestTrue(TEXT("A finite discovery has one available disclosed choice"),Choices.Num()==1&&Choices[0].bAvailable);
        E->Choose(0);const int32 Used=E->GetUsedSiteCount();const int64 Obols=F.Mode->Obols->GetOutstandingAmount();
        E->Choose(0);E->Interact();E->Choose(0);
        TestEqual(TEXT("Repeated callbacks do not consume a discovery twice"),E->GetUsedSiteCount(),Used);
        TestEqual(TEXT("Repeated callbacks cannot repeat its reward"),F.Mode->Obols->GetOutstandingAmount(),Obols);
        const auto* Actor=F.SiteAt(Site.Position);TestTrue(TEXT("A used discovery keeps its visible body"),Actor&&Actor->bConsumed&&Actor->HasVisibleBody());
        if(Actor&&Site.Kind==ERogueWorldSite::MemorialBrazier)
            TestTrue(TEXT("Lighting a brazier activates its actual animated flame"),Actor->Flame->IsVisible()&&Actor->Flame->IsFlipbookActive());
    }
    TestEqual(TEXT("All three braziers are counted from the durable run ledger"),E->GetCausewayBrazierCount(),3);
    TestEqual(TEXT("All three alcoves are finite"),E->GetCausewayAlcoveCount(),3);
    TestEqual(TEXT("Alcoves provide exactly eight obols each"),F.Mode->Obols->GetOutstandingAmount()-InitialObols,int64(24));
    TestEqual(TEXT("Alcoves provide exactly eight raw experience each"),E->GetOutstandingExperience()-InitialXP,int64(24));
    TestEqual(TEXT("Discoveries do not heal"),F.Hero->Health,Life);
    TestEqual(TEXT("Discoveries do not create equipment"),E->GetPendingRewardCount(),0);
    TestEqual(TEXT("Discoveries do not create extra Scrolls"),F.Mode->PowerScrolls->GetRecordCount(),Scrolls);
    const FVector Court(-18432,0,0);F.Visit(Court);E->Interact();E->Choose(0);
    TestTrue(TEXT("The optional guardian court begins once"),E->HasActiveEncounter());
    TArray<ARogueEnemy*> Guards;
    for(ARogueEnemy* Enemy:F.Mode->Enemies)if(E->IsEncounterEnemy(Enemy))Guards.Add(Enemy);
    TestEqual(TEXT("The court has a Titan and three escorts"),Guards.Num(),4);
    int32 Titans=0,Hoplites=0;
    for(ARogueEnemy* Enemy:Guards)
    {
        Titans+=Enemy->Kind==ARogueEnemy::GatebreakerTitanKind;Hoplites+=Enemy->Kind==ARogueEnemy::OathboundHopliteKind;
        for(int32 Hit=0;Hit<50&&!Enemy->bDead;++Hit)Enemy->TakeHit(1000000,false);
    }
    TestEqual(TEXT("Optional guardian is an ordinary apex identity"),Titans,1);TestEqual(TEXT("Its escorts use the Causeway shield roster"),Hoplites,3);
    E->Tick(.1f);TestTrue(TEXT("Actual defender deaths complete the optional encounter"),E->IsCausewayGuardianComplete());
    const int64 Paid=F.Mode->Obols->GetOutstandingAmount();E->Choose(0);E->Interact();E->Choose(0);
    TestEqual(TEXT("A completed guardian cannot pay twice"),F.Mode->Obols->GetOutstandingAmount(),Paid);
    TestEqual(TEXT("The optional court gives no equipment"),E->GetPendingRewardCount(),0);
    TestEqual(TEXT("The optional court gives no Power Scroll"),F.Mode->PowerScrolls->GetRecordCount(),Scrolls);
    F.Visit(FVector::ZeroVector);E->StartScarcityObjective();TArray<FVector> Route;
    TestTrue(TEXT("The Spring has a finite route"),E->GetScarcityRoute(Route)&&Route.Num()>1);
    TestTrue(TEXT("The Spring uses its reachable side platform"),E->GetScarcityObjectiveLogicalPosition().Equals(FVector(13824,1080,0),.01));
    for(int32 I=1;I<Route.Num();++I)TestTrue(TEXT("The real Spring route stays on the deck"),ARogueArena::IsWaterPathClear(Route[I-1],Route[I],URoguePowerScrolls::GroundRadius,F.Mode));
    F.Hero->SetActorLocation({60000,0,0});F.Arena->RebaseIfNeeded();
    for(const auto& Site:RogueCausewayWorld::Sites())if(RogueCausewayWorld::IsDiscovery(Site.Kind))
    {
        F.Visit(Site.Position);E->Interact();TestFalse(TEXT("Consumed sites do not reopen after streaming and rebase"),E->HasChoice());
        const auto* Actor=F.SiteAt(Site.Position);TestTrue(TEXT("Consumed bodies reconstruct after rebase"),Actor&&Actor->bConsumed&&Actor->HasVisibleBody());
        if(Actor&&Site.Kind==ERogueWorldSite::MemorialBrazier)
            TestTrue(TEXT("A relit streamed brazier keeps its flame"),Actor->Flame->IsVisible()&&Actor->Flame->IsFlipbookActive());
    }
    TestEqual(TEXT("Brazier recovery benefit survives rebase"),E->GetCausewayBrazierCount(),3);
    F.Visit({13824,1080,0});TestTrue(TEXT("The Spring's actor follows logical rebase"),E->GetScarcityObjectiveActor()!=nullptr);
    E->Interact();E->Choose(1);TestTrue(TEXT("The reachable Spring can be claimed"),E->IsScarcityObjectiveClaimed());
    E->Reset();E->RefreshPresentation();
    TestEqual(TEXT("A new run clears brazier recovery benefits"),E->GetCausewayBrazierCount(),0);
    TestEqual(TEXT("A new run clears finite alcove consumption"),E->GetCausewayAlcoveCount(),0);
    TestFalse(TEXT("A new run clears guardian completion"),E->IsCausewayGuardianComplete());
    TestFalse(TEXT("A new run clears the Spring claim"),E->IsScarcityObjectiveClaimed());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewaySparksTest,"ProjectRogue.Causeway.World.TwoIndependentChalicesStreamingRebaseAndPayment",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewaySparksTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Shores has no Evolution opportunity"),RogueMaps::EvolutionOpportunities(RogueMaps::Shores()),0);
    TestEqual(TEXT("Dunes keeps one Evolution opportunity"),RogueMaps::EvolutionOpportunities(RogueMaps::Dunes()),1);
    TestEqual(TEXT("Causeway has two Evolution opportunities"),RogueMaps::EvolutionOpportunities(RogueMaps::Causeway()),2);
    TestTrue(TEXT("Chalice edge markers have distinct negative identities"),URogueDivinity::GetDivineSparkMarkerId(0)<0&&
        URogueDivinity::GetDivineSparkMarkerId(1)<0&&URogueDivinity::GetDivineSparkMarkerId(0)!=URogueDivinity::GetDivineSparkMarkerId(1));
    for(int32 First:{0,1})
    {
        RogueCausewayWorldTests::FWorld F;if(!TestTrue(TEXT("Isolated two-chalice world"),F.Initialize()))return false;
        auto* D=F.Mode->Divinity.Get();D->Reset();F.Visit(FVector::ZeroVector);D->StartDivineSpark();
        F.Mode->MaximumEnemies=1;
        const FVector AmbientPosition=F.Hero->GetActorLocation();
        if(!TestNotNull(TEXT("Ordinary population can be saturated before visiting a chalice"),
            F.Mode->SpawnEnemy(ARogueEnemy::SepulchralArbalistKind,&AmbientPosition)))return false;
        TestEqual(TEXT("Causeway creates exactly two durable records"),D->GetDivineSparkRewardCount(),2);
        const int64 Ids[]={D->GetDivineSparkRewardId(0),D->GetDivineSparkRewardId(1)};
        TestTrue(TEXT("Both records own distinct nonzero reward identities"),Ids[0]>0&&Ids[1]>0&&Ids[0]!=Ids[1]);
        D->StartDivineSpark();TestEqual(TEXT("Repeated start does not recreate either reward"),D->GetDivineSparkRewardId(1),Ids[1]);
        for(int32 Index=0;Index<2;++Index)
        {
            FVector Position;TestTrue(TEXT("Both uncollected chalices are marked"),D->GetDivineSparkMarker(Position,Index));
            TestTrue(TEXT("Chalices lie on opposite distant bridge courts"),Position.Equals(FVector(Index==0?-110592.:110592.,0,0),.01));
            TArray<FVector> Route;TestTrue(TEXT("Each chalice has its own route"),D->GetDivineSparkRoute(Route,Index)&&Route.Num()>1);
            for(int32 I=1;I<Route.Num();++I)TestTrue(TEXT("Chalice routes remain on actual floor"),ARogueArena::IsWaterPathClear(Route[I-1],Route[I],30,F.Mode));
        }
        FVector FirstPosition;D->GetDivineSparkMarker(FirstPosition,First);F.Visit(FirstPosition+FVector(200,0,0));D->TickDivineSpark(1.f);
        auto* OldActor=D->GetDivineSparkActor(First);if(!TestNotNull(TEXT("Approaching either side materializes its reward"),OldActor))return false;
        TestFalse(TEXT("A chalice cannot be collected remotely"),OldActor->TryCollect());
        auto* Forged=F.World->SpawnActor<ARoguePickup>(OldActor->GetActorLocation(),FRotator::ZeroRotator);Forged->InitializeDivineSpark(Ids[First]);
        F.Hero->SetActorLocation(Forged->GetActorLocation());TestFalse(TEXT("A copied reward ID cannot mint currency"),Forged->TryCollect());Forged->Destroy();
        TestFalse(TEXT("The genuine chalice remains sealed at collection range"),OldActor->TryCollect());
        TestEqual(TEXT("A local objective creates exactly five defenders"),D->DivineSparkRecords[First].Guards.Num(),5);
        TestEqual(TEXT("Spark reserve does not consume ordinary population"),F.Mode->GetOrdinaryEnemyPopulationCount(),1);
        TestEqual(TEXT("Spark guardians do not consume scheduled champion slots"),F.Mode->GetScheduledEncounterPopulationCount(true),0);
        auto* Survivor=D->DivineSparkRecords[First].Guards[0].Actor.Get();
        if(!TestNotNull(TEXT("Champion guard has a real actor"),Survivor))return false;
        Survivor->Health*=.5f;const float SavedHealth=Survivor->Health;
        D->TickDivineSpark(1.f);
        const FVector Home=Survivor->DivineSparkGuardHome;
        Survivor->SetActorLocation(Home+FVector(1800,0,0));F.Visit(FVector::ZeroVector);
        D->TickDivineSpark(1.f);TestTrue(TEXT("A lured defender remains active while returning"),Survivor->IsActorTickEnabled());
        bool bSmoothReturn=true;
        for(int32 Step=0;Step<300;++Step)
        {
            const FVector Before=Survivor->GetActorLocation();Survivor->Tick(.1f);
            bSmoothReturn&=FVector::Dist2D(Before,Survivor->GetActorLocation())<100.f;
            if(FVector::DistSquared2D(Survivor->GetActorLocation(),Home)<FMath::Square(450.f)&&!Survivor->bDivineSparkReturningHome)break;
        }
        TestTrue(TEXT("A lured guardian walks home without teleporting"),bSmoothReturn&&FVector::DistSquared2D(Survivor->GetActorLocation(),Home)<FMath::Square(600.f));
        F.Visit(FVector::ZeroVector);D->TickDivineSpark(1.f);TestNull(TEXT("Distant chalice presentation unloads"),D->GetDivineSparkActor(First));
        TestFalse(TEXT("Distant surviving guardian stops simulating"),Survivor->IsActorTickEnabled());
        TestFalse(TEXT("A guardian never relocates into ambient pursuit"),Survivor->CanRelocateForPursuit());
        TestFalse(TEXT("A removed presentation cannot collect its old record"),D->CollectDivineSpark(Ids[First],OldActor));
        F.Hero->SetActorLocation({60000,0,0});F.Arena->RebaseIfNeeded();
        for(int32 Step=0;Step<2;++Step)
        {
            const int32 Index=Step==0?First:1-First;FVector Position;
            TestTrue(TEXT("Each pending reward survives a manual rebase"),D->GetDivineSparkMarker(Position,Index));
            const FVector Expected(Index==0?-110592.:110592.,0,0);
            TestTrue(TEXT("Rebased marker keeps its own logical court"),F.Arena->ToLogicalPosition(Position).Equals(Expected,.01));
            F.Visit(Expected);D->TickDivineSpark(1.f);auto* Actor=D->GetDivineSparkActor(Index);
            if(!TestNotNull(TEXT("Revisiting reconstructs the correct chalice"),Actor))return false;
            TestTrue(TEXT("Causeway pickup uses new measured Chalice art"),Actor->CrystalArt->GetArtTexture()&&
                Actor->CrystalArt->GetArtTexture()->GetPathName().Contains(TEXT("/MourningCauseway/Props/T_Chalice")));
            if(Step==0)
            {
                TestTrue(TEXT("The same guardian survives streaming and rebase"),D->DivineSparkRecords[Index].Guards[0].Actor.Get()==Survivor);
                TestEqual(TEXT("Streaming never heals an injured guardian"),Survivor->Health,SavedHealth);
                Survivor->Destroy();F.Mode->Enemies.Remove(Survivor);D->TickDivineSpark(1.f);
                auto* Replacement=D->DivineSparkRecords[Index].Guards[0].Actor.Get();
                if(!TestNotNull(TEXT("Unexpected removal retries its original slot"),Replacement))return false;
                TestEqual(TEXT("Retry preserves health instead of awarding a free clear"),Replacement->Health,SavedHealth);
                TestEqual(TEXT("Unslain replacement still counts as a defender"),D->GetDivineSparkDefendersRemaining(Index),5);
            }
            for(auto& Guard:D->DivineSparkRecords[Index].Guards)if(auto* Enemy=Guard.Actor.Get())
            {
                for(int32 Hit=0;Hit<3&&!Enemy->bDead;++Hit)Enemy->TakeHit(Enemy->MaxHealth*1000.f,false);
                TestFalse(TEXT("A duplicate defeat cannot pay again"),D->RecordDivineSparkGuardDefeat(Enemy));
            }
            TestTrue(TEXT("All five real deaths unseal only this chalice"),D->IsDivineSparkUnsealed(Index));
            TestFalse(TEXT("No eligible unfunded power means no collection in either order"),Actor->TryCollect());
            TestTrue(TEXT("Cleared guardians leave the eligibility shield up"),Actor->IsDivineSparkShielded());
            const FName Parent=Step==0?FName(TEXT("MoonScythe")):FName(TEXT("Thunderbolt"));
            F.Mode->BoonRanks[URogueDivinity::FindPower(Parent)]=1;D->EvolutionImprovements.Add(Parent,2);
            D->RecordEvolutionImprovement(Parent,1);
            TestFalse(TEXT("The third committed upgrade releases this shield"),Actor->IsDivineSparkShielded());
            TestTrue(TEXT("Either pickup order collects successfully"),Actor->TryCollect());
            TestFalse(TEXT("Duplicate collection is rejected"),Actor->TryCollect());
            TestEqual(TEXT("Each reward reserves one Spark for mandatory selection"),D->GetDivineSparkCount(),1);
            TestEqual(TEXT("Banked currency funds every remaining eligible power"),D->GetUnfundedEvolutionPowerCount(),0);
            TestEqual(TEXT("Quest collection count tracks both rewards independently"),D->GetCollectedDivineSparkCount(),Step+1);
            TestFalse(TEXT("Only the collected marker disappears"),D->GetDivineSparkMarker(Position,Index));
            if(Step==0)TestTrue(TEXT("The other marker remains after the first collection"),D->GetDivineSparkMarker(Position,1-Index));
            F.Mode->ToggleRunOverview();F.Mode->TogglePause();
            TestTrue(TEXT("The pending Evolution cannot be banked by backing out"),D->IsEvolutionChoiceRequired()&&F.Mode->Phase==ERoguePhase::Paused);
            const auto Branches=RoguePowerAscension::ForParent(Parent);
            TestTrue(TEXT("Valid parent selection alone completes the pickup"),D->TryAscend(Branches[0]->Id));
            TestTrue(TEXT("Collection flow resumes once with no banked currency"),F.Mode->Phase==ERoguePhase::Playing&&!D->IsEvolutionChoiceRequired()&&D->GetDivineSparkCount()==0);
        }
        F.Visit(FVector::ZeroVector);D->TickDivineSpark(1.f);
        TestNull(TEXT("First consumed chalice cannot respawn"),D->GetDivineSparkActor(0));
        TestNull(TEXT("Second consumed chalice cannot respawn"),D->GetDivineSparkActor(1));
        TestEqual(TEXT("Two pickups resolve two different parents"),D->GetAscensionBranch(TEXT("MoonScythe"))+D->GetAscensionBranch(TEXT("Thunderbolt")),2);
        TestEqual(TEXT("Spending does not erase both collection achievements"),D->GetCollectedDivineSparkCount(),2);
        D->Reset();F.Mode->bRunOverviewOpen=false;F.Mode->Phase=ERoguePhase::Playing;F.Visit(FVector::ZeroVector);D->StartDivineSpark();
        TestEqual(TEXT("New run resets currency and collection state"),D->GetDivineSparkCount()+D->GetCollectedDivineSparkCount(),0);
        TestTrue(TEXT("New run rejects stale IDs for either side"),D->GetDivineSparkRewardId(0)!=Ids[0]&&D->GetDivineSparkRewardId(1)!=Ids[1]);
        D->Reset();F.Mode->ActiveMapId=RogueMaps::Dunes();F.Arena->SetExpeditionMap(RogueMaps::Dunes());F.Arena->SetSanctuary(false);D->StartDivineSpark();
        TestEqual(TEXT("Starting Dunes after Causeway restores the original single reward"),D->GetDivineSparkRewardCount(),1);
    }
    return true;
}
#endif
