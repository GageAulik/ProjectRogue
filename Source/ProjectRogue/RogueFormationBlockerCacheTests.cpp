#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFormationBlockerCacheTest,"ProjectRogue.Encounters.FormationBlockerCacheMatchesFullScanAndLiveState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFormationBlockerCacheTest::RunTest(const FString&)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated shield movement world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    ON_SCOPE_EXIT{World->bInTick=false;World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* M=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();M->Hero=Hero;M->bArtPreview=true;
    for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
    M->Progression=URogueProgression::CreateTransientProfile(GI);M->Phase=ERoguePhase::Playing;
    Hero->SetActorLocation(FVector(10000,10000,0));M->Enemies.Reserve(256);
    const auto Spawn=[&](int32 Kind,FVector At)
    {auto* E=World->SpawnActor<ARogueEnemy>(At,FRotator::ZeroRotator);E->Initialize(Kind,1.f);M->Enemies.Add(E);return E;};
    auto* Self=Spawn(ARogueEnemy::ShieldSkeletonKind,FVector::ZeroVector);
    for(int32 I=0;I<120;++I)Spawn(I%4?0:ARogueEnemy::ShieldSkeletonKind,FVector(600+I*7,600,0));
    auto* Ring=Spawn(ARogueEnemy::ShieldSkeletonKind,FVector(95,5,0));
    auto* Pincer=Spawn(ARogueEnemy::ShieldSkeletonKind,FVector(55,65,0));
    auto* NewMember=Spawn(ARogueEnemy::ShieldSkeletonKind,FVector(-50,50,0));
    const auto Assign=[&](ARogueEnemy* E,ERogueEnemyFormationRole Role)
    {E->ConfigureFormation(Role,FVector::ZeroVector,FVector::ForwardVector,0,1,300.f,1.f,0.f,71);};
    Assign(Ring,ERogueEnemyFormationRole::ShieldRing);Assign(Pincer,ERogueEnemyFormationRole::ShieldPincer);
    const auto Reference=[&](FVector From,FVector To)
    {
        // Exact pre-cache path for an ordinary, unformed large-shield enemy.
        FVector Result=ARogueArena::ResolveMovement(From,To,Self->CollisionRadius,Self);
        Result=RogueEnemyFormations::StopBeforeCircle(From,Result,Hero->GetActorLocation(),Self->CollisionRadius+24.f);
        for(const ARogueEnemy* Other:M->Enemies)
            if(IsValid(Other)&&Other!=Self&&(Other->IsIntactShieldRingMember()||Other->IsIntactShieldPincerMember()))
                Result=RogueEnemyFormations::StopBeforeCircle(From,Result,Other->GetActorLocation(),Self->CollisionRadius+Other->CollisionRadius+2.f);
        return ARogueArena::IsPositionClear(Result,Self->CollisionRadius,Self)?Result:From;
    };
    const auto Parity=[&](const TCHAR* Message)
    {
        FRandomStream R(714);
        for(int32 I=0;I<80;++I)
        {
            const FVector From(R.FRandRange(-150,150),R.FRandRange(-150,150),0);
            const FVector To=From+FVector(R.FRandRange(-180,180),R.FRandRange(-180,180),0);
            TestTrue(Message,Self->ResolveEnemyMovement(From,To)==Reference(From,To));
        }
    };
    World->bInTick=true; // Exercise the same-frame production reuse branch.
    Parity(TEXT("Cached shields produce exactly the old full-registry movement result"));
    TestEqual(TEXT("Only intact formation members enter the candidate set"),M->GetIntactFormationBlockers().Num(),2);
    TestEqual(TEXT("Eighty movement queries build membership once within the frame"),M->FormationBlockersBuilds,uint64(1));
    TestTrue(TEXT("Candidate order is the original registry order"),M->GetIntactFormationBlockers()[0].Get()==Ring&&M->GetIntactFormationBlockers()[1].Get()==Pincer);
    Ring->SetActorLocation(FVector(-60,30,0));Pincer->SetActorLocation(FVector(10,-25,0));
    Parity(TEXT("Live moving members are read without a stale cached transform"));
    TestEqual(TEXT("Member movement does not rebuild membership"),M->FormationBlockersBuilds,uint64(1));
    Assign(NewMember,ERogueEnemyFormationRole::ShieldPincer);Parity(TEXT("Same-frame assignment immediately adds a new blocker"));
    TestEqual(TEXT("Formation assignment invalidates membership"),M->GetIntactFormationBlockers().Num(),3);
    Pincer->ReleaseFormation();Parity(TEXT("Same-frame release removes blocking formation membership"));
    TestEqual(TEXT("Formation release invalidates membership"),M->GetIntactFormationBlockers().Num(),2);
    // Direct state changes deliberately omit notification; the consumer still
    // rechecks the live shield/death flags rather than trusting cached entries.
    Ring->Shield=0.f;Parity(TEXT("A shield broken after caching immediately ceases to block"));
    NewMember->bDead=true;Parity(TEXT("A death after caching immediately ceases to block"));
    Ring->Shield=Ring->MaxShield;NewMember->bDead=false;M->InvalidateFormationBlockers();
    M->Enemies.Add(Ring);Parity(TEXT("Duplicate registry rows preserve sequential collision behavior"));
    const auto& Duplicates=M->GetIntactFormationBlockers();
    TestTrue(TEXT("The reduced registry preserves duplicate row order"),Duplicates.Num()==3&&Duplicates[0].Get()==Ring&&Duplicates[1].Get()==NewMember&&Duplicates[2].Get()==Ring);
    const FVector Offset(24576,-24576,0);
    for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E!=Ring)E->ApplyWorldOffset(Offset,false);
    Ring->ApplyWorldOffset(Offset,false);Hero->ApplyWorldOffset(Offset,false);M->ApplyWorldOffset(Offset,false);
    const FVector From=Offset+FVector(-150,25,0),To=Offset+FVector(100,25,0);
    TestTrue(TEXT("World rebasing preserves exact movement against shifted members"),Self->ResolveEnemyMovement(From,To)==Reference(From,To));
    Ring->Destroy();Parity(TEXT("Destroyed members are safe before registry cleanup"));
    // Outside a real world tick, fixture edits can preserve array data/count.
    // They must still refresh the candidate set and its order on every call.
    World->bInTick=false;
    Assign(Pincer,ERogueEnemyFormationRole::ShieldRing);
    const uint64 BeforeManual=M->FormationBlockersBuilds;M->GetIntactFormationBlockers();
    M->Enemies.Swap(M->Enemies.IndexOfByKey(NewMember),M->Enemies.IndexOfByKey(Pincer));
    const auto& Reordered=M->GetIntactFormationBlockers();
    TestTrue(TEXT("Manual registry reorder is reflected without an explicit invalidation"),Reordered.Num()==2&&Reordered[0].Get()==NewMember&&Reordered[1].Get()==Pincer);
    TestEqual(TEXT("Manual queries always refresh membership"),M->FormationBlockersBuilds,BeforeManual+2);
    Parity(TEXT("Manual edits retain the exact old movement result"));
    World->bInTick=true;M->ClearRunActors();
    TestTrue(TEXT("Run reset drops the previous formation cache"),M->GetIntactFormationBlockers().IsEmpty());
    return true;
}
#endif
