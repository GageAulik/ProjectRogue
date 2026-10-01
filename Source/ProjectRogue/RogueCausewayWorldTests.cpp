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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayLayoutTest,"ProjectRogue.Causeway.World.FiniteFloorLanesGapsAndObjectiveRoutes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayLayoutTest::RunTest(const FString& Parameters)
{
    using namespace RogueCausewayWorld;
    TestEqual(TEXT("Causeway length is finite and centered on spawn"),Length,48000.);
    for(double Y:{-500.,0.,500.})
        TestTrue(TEXT("Three usable lanes connect both ends"),IsSegmentClear({Start+60,Y,0},{End-60,Y,0},48));
    TestFalse(TEXT("The left end cannot be crossed"),IsWalkable({Start-1,0,0}));
    TestFalse(TEXT("The right end cannot be crossed"),IsWalkable({End+1,0,0}));
    TestFalse(TEXT("Spectral water is not floor"),IsWalkable({0,1800,0},32));
    TestTrue(TEXT("Movement at the end remains on deck"),IsWalkable(ResolveSegment({End-200,0,0},{End+1000,0,0},48),48));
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
    TArray<FVector> Destinations={{-7680,0,0},{7680,0,0},{-13824,0,0},{13824,0,0},{4608,1080,0}};
    for(const auto& Site:Sites())Destinations.Add(Site.Position);
    for(const FVector From:{FVector(-23500,-500,0),FVector::ZeroVector,FVector(23500,500,0)})for(const FVector To:Destinations)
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
    // Force the existing manual rebase as a durability probe. Normal traversal
    // ends before its threshold; no out-of-bounds position is a gameplay route.
    F.Hero->SetActorLocation({60000,0,0});F.Arena->RebaseIfNeeded();
    TestTrue(TEXT("The durability probe really shifted the local origin"),F.Arena->RebaseCount>0);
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
    const FVector Court(-6144,0,0);F.Visit(Court);E->Interact();E->Choose(0);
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
    TestTrue(TEXT("The Spring uses its reachable side platform"),E->GetScarcityObjectiveLogicalPosition().Equals(FVector(4608,1080,0),.01));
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
    F.Visit({4608,1080,0});TestTrue(TEXT("The Spring's actor follows logical rebase"),E->GetScarcityObjectiveActor()!=nullptr);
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
    TestEqual(TEXT("Shores keeps one Evolution opportunity"),RogueMaps::EvolutionOpportunities(RogueMaps::Shores()),1);
    TestEqual(TEXT("Dunes keeps one Evolution opportunity"),RogueMaps::EvolutionOpportunities(RogueMaps::Dunes()),1);
    TestEqual(TEXT("Causeway has two Evolution opportunities"),RogueMaps::EvolutionOpportunities(RogueMaps::Causeway()),2);
    TestTrue(TEXT("Chalice edge markers have distinct negative identities"),URogueDivinity::GetDivineSparkMarkerId(0)<0&&
        URogueDivinity::GetDivineSparkMarkerId(1)<0&&URogueDivinity::GetDivineSparkMarkerId(0)!=URogueDivinity::GetDivineSparkMarkerId(1));
    for(int32 First:{0,1})
    {
        RogueCausewayWorldTests::FWorld F;if(!TestTrue(TEXT("Isolated two-chalice world"),F.Initialize()))return false;
        auto* D=F.Mode->Divinity.Get();D->Reset();F.Visit(FVector::ZeroVector);D->StartDivineSpark();
        TestEqual(TEXT("Causeway creates exactly two durable records"),D->GetDivineSparkRewardCount(),2);
        const int64 Ids[]={D->GetDivineSparkRewardId(0),D->GetDivineSparkRewardId(1)};
        TestTrue(TEXT("Both records own distinct nonzero reward identities"),Ids[0]>0&&Ids[1]>0&&Ids[0]!=Ids[1]);
        D->StartDivineSpark();TestEqual(TEXT("Repeated start does not recreate either reward"),D->GetDivineSparkRewardId(1),Ids[1]);
        for(int32 Index=0;Index<2;++Index)
        {
            FVector Position;TestTrue(TEXT("Both uncollected chalices are marked"),D->GetDivineSparkMarker(Position,Index));
            TestTrue(TEXT("Chalices lie on opposite finite bridge courts"),Position.Equals(FVector(Index==0?-13824.:13824.,0,0),.01));
            TArray<FVector> Route;TestTrue(TEXT("Each chalice has its own route"),D->GetDivineSparkRoute(Route,Index)&&Route.Num()>1);
            for(int32 I=1;I<Route.Num();++I)TestTrue(TEXT("Chalice routes remain on actual floor"),ARogueArena::IsWaterPathClear(Route[I-1],Route[I],30,F.Mode));
        }
        FVector FirstPosition;D->GetDivineSparkMarker(FirstPosition,First);F.Visit(FirstPosition+FVector(200,0,0));D->TickDivineSpark(1.f);
        auto* OldActor=D->GetDivineSparkActor(First);if(!TestNotNull(TEXT("Approaching either side materializes its reward"),OldActor))return false;
        TestFalse(TEXT("A chalice cannot be collected remotely"),OldActor->TryCollect());
        auto* Forged=F.World->SpawnActor<ARoguePickup>(OldActor->GetActorLocation(),FRotator::ZeroRotator);Forged->InitializeDivineSpark(Ids[First]);
        F.Hero->SetActorLocation(Forged->GetActorLocation());TestFalse(TEXT("A copied reward ID cannot mint currency"),Forged->TryCollect());Forged->Destroy();
        F.Visit(FVector::ZeroVector);D->TickDivineSpark(1.f);TestNull(TEXT("Distant chalice presentation unloads"),D->GetDivineSparkActor(First));
        TestFalse(TEXT("A removed presentation cannot collect its old record"),D->CollectDivineSpark(Ids[First],OldActor));
        F.Hero->SetActorLocation({60000,0,0});F.Arena->RebaseIfNeeded();
        for(int32 Step=0;Step<2;++Step)
        {
            const int32 Index=Step==0?First:1-First;FVector Position;
            TestTrue(TEXT("Each pending reward survives a manual rebase"),D->GetDivineSparkMarker(Position,Index));
            const FVector Expected(Index==0?-13824.:13824.,0,0);
            TestTrue(TEXT("Rebased marker keeps its own logical court"),F.Arena->ToLogicalPosition(Position).Equals(Expected,.01));
            F.Visit(Expected);D->TickDivineSpark(1.f);auto* Actor=D->GetDivineSparkActor(Index);
            if(!TestNotNull(TEXT("Revisiting reconstructs the correct chalice"),Actor))return false;
            TestTrue(TEXT("Causeway pickup uses new measured Chalice art"),Actor->CrystalArt->GetArtTexture()&&
                Actor->CrystalArt->GetArtTexture()->GetPathName().Contains(TEXT("/MourningCauseway/Props/T_Chalice")));
            TestTrue(TEXT("Either pickup order collects successfully"),Actor->TryCollect());
            TestFalse(TEXT("Duplicate collection is rejected"),Actor->TryCollect());
            TestEqual(TEXT("Each reward adds one banked Spark"),D->GetDivineSparkCount(),Step+1);
            TestEqual(TEXT("Quest collection count tracks both rewards independently"),D->GetCollectedDivineSparkCount(),Step+1);
            TestFalse(TEXT("Only the collected marker disappears"),D->GetDivineSparkMarker(Position,Index));
            if(Step==0)TestTrue(TEXT("The other marker remains after the first collection"),D->GetDivineSparkMarker(Position,1-Index));
        }
        F.Visit(FVector::ZeroVector);D->TickDivineSpark(1.f);
        TestNull(TEXT("First consumed chalice cannot respawn"),D->GetDivineSparkActor(0));
        TestNull(TEXT("Second consumed chalice cannot respawn"),D->GetDivineSparkActor(1));
        const FName Moon(TEXT("MoonScythe")),Lightning(TEXT("Thunderbolt"));
        F.Mode->BoonRanks[URogueDivinity::FindPower(Moon)]=1;F.Mode->BoonRanks[URogueDivinity::FindPower(Lightning)]=1;
        D->EvolutionImprovements.Add(Moon,2);D->EvolutionImprovements.Add(Lightning,3);
        F.Mode->bRunOverviewOpen=true;F.Mode->Phase=ERoguePhase::Paused;
        const auto MoonBranches=RoguePowerAscension::ForParent(Moon),LightningBranches=RoguePowerAscension::ForParent(Lightning);
        if(!TestTrue(TEXT("Fixture parents each have an Evolution"),MoonBranches.Num()>1&&!LightningBranches.IsEmpty()))return false;
        TestFalse(TEXT("Two pickups do not weaken the three-upgrade requirement"),D->TryAscend(MoonBranches[0]->Id));
        TestEqual(TEXT("An ineligible selection preserves both Sparks"),D->GetDivineSparkCount(),2);
        D->EvolutionImprovements.Add(Moon,3);
        TestTrue(TEXT("First eligible power spends one Spark"),D->TryAscend(MoonBranches[0]->Id));
        TestFalse(TEXT("A parent cannot buy a second Evolution with the other Spark"),D->TryAscend(MoonBranches[1]->Id));
        TestEqual(TEXT("Rejected second branch preserves the remaining Spark"),D->GetDivineSparkCount(),1);
        TestTrue(TEXT("A second eligible parent may spend the second Spark"),D->TryAscend(LightningBranches[0]->Id));
        TestEqual(TEXT("Exactly two successful Evolutions exhaust the bank"),D->GetDivineSparkCount(),0);
        TestEqual(TEXT("Spending does not erase the two collection achievements"),D->GetCollectedDivineSparkCount(),2);
        D->Reset();F.Mode->bRunOverviewOpen=false;F.Mode->Phase=ERoguePhase::Playing;F.Visit(FVector::ZeroVector);D->StartDivineSpark();
        TestEqual(TEXT("New run resets currency and collection state"),D->GetDivineSparkCount()+D->GetCollectedDivineSparkCount(),0);
        TestTrue(TEXT("New run rejects stale IDs for either side"),D->GetDivineSparkRewardId(0)!=Ids[0]&&D->GetDivineSparkRewardId(1)!=Ids[1]);
        D->Reset();F.Mode->ActiveMapId=RogueMaps::Dunes();F.Arena->SetExpeditionMap(RogueMaps::Dunes());F.Arena->SetSanctuary(false);D->StartDivineSpark();
        TestEqual(TEXT("Starting Dunes after Causeway restores the original single reward"),D->GetDivineSparkRewardCount(),1);
    }
    return true;
}
#endif
