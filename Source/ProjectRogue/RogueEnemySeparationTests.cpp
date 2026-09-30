#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemySeparation.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueRingValidationGeometry.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueEncounterDirector.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace RogueEnemySeparationTests
{
FVector Reference(const TArray<TObjectPtr<ARogueEnemy>>& Registry,const ARogueEnemy* Self,FVector Position)
{
    // Independent copy of the pre-optimization loop, including overlap direction,
    // duplicate rows, float intermediates and the registry's accumulation order.
    FVector Separation=FVector::ZeroVector;
    for(ARogueEnemy* Other:Registry)
    {
        if(!IsValid(Other)||Other==Self||Other->bDead)continue;
        FVector Away=Position-Other->GetActorLocation();
        const float RequiredDistance=Self->CollisionRadius+Other->CollisionRadius+8.f;
        const float SquaredDistance=Away.SizeSquared2D();
        if(SquaredDistance<RequiredDistance*RequiredDistance)
        {
            if(SquaredDistance<1.f)Away=FVector(1,0,0).RotateAngleAxis((Self->GetUniqueID()%17)*21.17f,FVector::UpVector);
            Separation+=Away.GetSafeNormal2D()*(1.f-FMath::Sqrt(SquaredDistance)/RequiredDistance);
        }
    }
    return Separation;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEnemySeparationTest,"ProjectRogue.Encounters.SpatialSeparationMatchesBruteForceAndLiveTransforms",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEnemySeparationTest::RunTest(const FString&)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* M=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();M->Hero=Hero;M->bArtPreview=true;
    for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
    M->Progression=URogueProgression::CreateTransientProfile(GI);M->Phase=ERoguePhase::Playing;M->RunTime=400;
    Hero->SetActorLocation(FVector(10000,10000,0));Hero->Stats.MaxHealth=Hero->Health=100000;
    FRandomStream Random(170218);TArray<ARogueEnemy*> Actors;
    for(int32 I=0;I<540;++I)
    {
        const FVector Position((I%27)*91.f-1200.f+Random.FRandRange(-15,15),(I/27)*91.f-850.f+Random.FRandRange(-15,15),0);
        auto* Enemy=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);Enemy->Initialize(0,1);
        Enemy->CollisionRadius=Random.FRandRange(8.f,65.f);M->Enemies.Add(Enemy);Actors.Add(Enemy);
    }
    uint64 Frame=31;
    const auto Query=[&](ARogueEnemy* Self)
    {return M->EnemySeparation.Calculate(M->Enemies,Self,Self->GetActorLocation(),Frame,true);};
    const auto Equal=[&](const TCHAR* Label,ARogueEnemy* Self)
    {TestTrue(Label,Query(Self)==RogueEnemySeparationTests::Reference(M->Enemies,Self,Self->GetActorLocation()));};
    int64 CandidateTotal=0;
    for(ARogueEnemy* Self:Actors)
    {
        Equal(TEXT("Every sparse mixed-radius force exactly matches the old full scan"),Self);
        TestTrue(TEXT("Normal radii use the spatial broad phase"),M->EnemySeparation.DidLastQueryUseIndex());
        CandidateTotal+=M->EnemySeparation.GetLastCandidateCount();
    }
    TestEqual(TEXT("A frame builds its registry once for all540 queries"),M->EnemySeparation.GetBuildCount(),1);
    TestTrue(TEXT("Separated540-actor scene rejects over90percent of distant candidate checks"),CandidateTotal<540LL*540/10);
    AddInfo(FString::Printf(TEXT("Exact separation parity:540 actors, spatial candidates=%lld, previous scan=%d"),CandidateTotal,540*540));

    const int32 BeforeMoves=M->EnemySeparation.GetBuildCount();
    for(int32 I=0;I<Actors.Num();++I)
        Actors[I]->SetActorLocation(FVector(Random.FRandRange(-85,85),Random.FRandRange(-85,85),0));
    for(ARogueEnemy* Self:Actors)Equal(TEXT("Same-frame transformed dense crowd retains every overlapping neighbor"),Self);
    TestEqual(TEXT("Transform callbacks move cells without rebuilding the registry"),M->EnemySeparation.GetBuildCount(),BeforeMoves);

    Actors[1]->SetActorLocation(Actors[0]->GetActorLocation());
    Actors[2]->SetActorLocation(FVector(127.999,-128.001,0));Actors[3]->SetActorLocation(FVector(128.001,-127.999,0));
    M->Enemies.Add(Actors[1]); // The original loop counts duplicate rows; preserve that rule.
    Equal(TEXT("Exact overlap fallback direction and duplicate rows retain their old force"),Actors[0]);
    Equal(TEXT("Negative and positive cell-boundary neighbors cannot disappear"),Actors[2]);
    Actors[1]->SetActorLocation(FVector(-128.01,127.99,0));
    Equal(TEXT("One transform updates every duplicate registry row"),Actors[0]);
    Actors[4]->bDead=true;Equal(TEXT("Death is filtered immediately before deferred registry cleanup"),Actors[0]);
    Actors[5]->Destroy();Equal(TEXT("Destroyed actors leave the broad phase safely in the same frame"),Actors[0]);
    Actors[6]->SetActorLocation(FVector(-2000,2000,0));
    Equal(TEXT("Pursuit target begins outside the measured neighborhood"),Actors[2]);
    TestTrue(TEXT("Actual pursuit relocation accepts an ordinary uncommitted actor"),Actors[6]->RelocateForPursuit(Actors[2]->GetActorLocation()+FVector(20,0,0)));
    Equal(TEXT("Pursuit world-offset translation updates indexed cells immediately"),Actors[2]);

    const FVector Shift(-24576,24576,0);
    for(ARogueEnemy* Enemy:Actors)if(IsValid(Enemy))Enemy->ApplyWorldOffset(Shift,false);
    for(int32 I:{0,1,2,3,6,100,539})Equal(TEXT("Manual world rebasing preserves exact local-neighbor forces"),Actors[I]);
    M->ApplyWorldOffset(Shift,false);Equal(TEXT("Mode rebasing invalidates and safely rebuilds world-local data"),Actors[0]);

    // Production movement, not an explicit index-update call, changes a cell.
    const FVector Previous=Actors[0]->GetActorLocation();Actors[0]->Tick(.1f);
    TestTrue(TEXT("Live enemy movement was exercised"),Actors[0]->GetActorLocation()!=Previous);
    Equal(TEXT("Live enemy movement keeps exact same-frame neighbor queries"),Actors[1]);

    // Native harnesses also edit registry order/radii directly between manual ticks.
    M->Enemies.Swap(0,100);Actors[7]->CollisionRadius=100000.f;
    TestTrue(TEXT("Manual-world queries rebuild for direct fixture edits"),M->GetEnemySeparation(Actors[0],Actors[0]->GetActorLocation())==
        RogueEnemySeparationTests::Reference(M->Enemies,Actors[0],Actors[0]->GetActorLocation()));
    TestFalse(TEXT("Unbounded custom-radius queries fall back without a neighbor cap"),M->EnemySeparation.DidLastQueryUseIndex());
    Actors[7]->CollisionRadius=28.f;++Frame;
    Equal(TEXT("Next frame refreshes direct radius and registry edits"),Actors[0]);

    const auto OldActors=M->Enemies;for(ARogueEnemy* Enemy:OldActors)if(IsValid(Enemy))Enemy->Destroy();
    M->Enemies.Reset();M->EnemySeparation.Reset();++Frame;
    const FVector A(0,0,0),B(31,8,0);auto* First=M->SpawnEnemy(0,&A);auto* Second=M->SpawnEnemy(0,&B);
    if(!TestNotNull(TEXT("Real spawn path creates first actor after reset"),First)||!TestNotNull(TEXT("Real spawn path creates second actor after reset"),Second))return false;
    Equal(TEXT("Reset and fresh production spawns retain exact separation"),First);
    const int32 RingCount=RogueRingValidation::FinishPending(M,[&]{return M->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing);});
    TestTrue(TEXT("Actual complete-ring path creates a group for transform integration"),RingCount>0);
    ARogueEnemy* Ring=nullptr;for(ARogueEnemy* Enemy:M->Enemies)if(Enemy->IsIntactShieldRingMember()){Ring=Enemy;break;}
    if(Ring)
    {
        First->SetActorLocation(Ring->GetActorLocation()+FVector(25,18,0));
        const FVector RingStart=Ring->GetActorLocation();Equal(TEXT("Ring-neighbor query is primed before atomic movement"),First);
        const int32 BeforeRing=M->EnemySeparation.GetBuildCount();
        for(int32 Step=0;Step<30;++Step)
        {M->RunTime+=.1f;Ring->Tick(.1f);Equal(TEXT("Atomic group motion preserves same-frame neighbor parity"),First);}
        TestTrue(TEXT("Real ring contraction moved its members"),Ring->GetActorLocation()!=RingStart);
        TestEqual(TEXT("Atomic ring motion updates cells without invalidating every member"),M->EnemySeparation.GetBuildCount(),BeforeRing);
    }
    M->EnemySeparation.ConfigureProfiling(false);
    Equal(TEXT("Profiling the index preserves exact separation"),First);
    auto Profile=M->EnemySeparation.GetProfile();
    TestTrue(TEXT("Explicit diagnostic mode enables indexed profiling"),Profile.bEnabled&&!Profile.bFullScan);
    TestEqual(TEXT("One profiled query is counted"),Profile.Queries,uint64(1));
    TestEqual(TEXT("Indexed query is distinguished from a full scan"),Profile.IndexedQueries,uint64(1));
    TestEqual(TEXT("Real-frame reuse does not report a manual query"),Profile.ManualQueries,uint64(0));
    TestEqual(TEXT("Initial profiled query builds once"),Profile.Builds,uint64(1));
    TestEqual(TEXT("Initial profiled query has one frame"),Profile.Frames,uint64(1));
    TestEqual(TEXT("Maximum rebuilds per frame is recorded"),Profile.MaxBuildsPerFrame,uint64(1));
    const FVector MovedPosition=Second->GetActorLocation()+FVector(512,0,0);Second->SetActorLocation(MovedPosition);
    Equal(TEXT("Profiling live cell movement preserves exact separation"),First);
    Profile=M->EnemySeparation.GetProfile();
    TestTrue(TEXT("Live transform notifications and cell changes are counted"),Profile.Moves>0&&Profile.CellMoves>0);
    TestEqual(TEXT("Same-frame movement does not add a rebuild"),Profile.Builds,uint64(1));
    TestTrue(TEXT("Profiling timings remain finite and nonnegative"),FMath::IsFinite(Profile.QuerySeconds)&&Profile.QuerySeconds>=0.&&FMath::IsFinite(Profile.BuildSeconds)&&Profile.BuildSeconds>=0.&&FMath::IsFinite(Profile.MoveSeconds)&&Profile.MoveSeconds>=0.);
    M->EnemySeparation.ConfigureProfiling(true);
    Equal(TEXT("Diagnostic old-loop comparison preserves exact separation"),First);
    Profile=M->EnemySeparation.GetProfile();
    TestTrue(TEXT("Old-loop comparison identifies its mode"),Profile.bEnabled&&Profile.bFullScan);
    TestEqual(TEXT("Comparison mode counts a full-scan query"),Profile.FullScanQueries,uint64(1));
    TestEqual(TEXT("Comparison mode does not maintain a spatial index"),Profile.Builds,uint64(0));
    TestEqual(TEXT("Comparison mode visits the complete registry"),Profile.Candidates,uint64(M->Enemies.Num()));
    TestEqual(TEXT("Hypothetical brute-force candidate count matches actual comparison"),Profile.FullScanCandidates,Profile.Candidates);
    M->ClearRunActors();
    TestTrue(TEXT("Run cleanup empties the actor registry"),M->Enemies.IsEmpty());
    TestEqual(TEXT("Run cleanup discards cached candidate state"),M->EnemySeparation.GetLastCandidateCount(),0);
    TestFalse(TEXT("Run cleanup disables diagnostic profiling"),M->EnemySeparation.GetProfile().bEnabled);
    return true;
}
#endif
