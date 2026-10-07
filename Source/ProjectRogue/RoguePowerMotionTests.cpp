#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RoguePowerEvolution.h"
#include "RogueProjectile.h"
#include "RogueArena.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueMotionTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* M=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& C=GEngine->CreateNewWorldContext(EWorldType::Game);C.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);C.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());M=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();M->Hero=Hero;
        M->Progression=URogueProgression::CreateTransientProfile(GI);M->StartRun();
        // These delivery/rebase cases operate on an empty plane. The automatic
        // Shores arena would sample unrelated seeded terrain after the synthetic
        // coordinate shift (which deliberately does not rebase an arena).
        // The terrain cases below create their own explicit sanctuary fixture.
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        Reset();
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Reset()
    {
        for(ARogueEnemy* E:M->Enemies)if(IsValid(E))E->Destroy();M->Enemies.Reset();
        M->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,M->BoonRanks.Num());
        M->Divinity->Reset();M->Phase=ERoguePhase::Playing;M->Hero->Stats=FRogueStats();M->Hero->Stats.Damage=18.f;
        M->Hero->SetActorLocation(FVector::ZeroVector);M->Hero->SetManualAim(true,FVector(1000,0,0));
    }
    void Give(FName Id,int32 Rank=1){M->BoonRanks[URogueDivinity::FindPower(Id)]=Rank;}
    ARogueEnemy* Enemy(FVector P)
    {auto* E=World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);E->Health=E->MaxHealth=100000;E->CollisionRadius=10;M->Enemies.AddUnique(E);return E;}
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerMotionTest,"ProjectRogue.Divinity.CommittedPowerMotionBudgetsAndLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerMotionTest::RunTest(const FString& Parameters)
{
    RogueMotionTests::FWorld W;auto* M=W.M;auto* D=M->Divinity.Get();
    W.Give(TEXT("TidalWave"));W.Give(RoguePowerEvolution::MakeId(TEXT("TidalWave"),TEXT("Ebb")));
    auto* Near=W.Enemy(FVector(300,0,0));auto* Far=W.Enemy(FVector(650,0,0));
    D->BeginMotionPower(TEXT("TidalWave"),FVector::ZeroVector,FVector(650,0,0),80,100,.25f);
    D->TickMotionPowers(.1f);TestEqual(TEXT("Far target does not take an instant remote pulse"),Far->Health,100000.f);
    D->TickMotionPowers(.6f);TestTrue(TEXT("Crest hits along its committed lane"),Near->Health<100000.f);
    const float NearAfter=Near->Health;D->TickMotionPowers(.8f);
    TestEqual(TEXT("Terminal footprint cannot duplicate a travel hit"),Near->Health,NearAfter);
    TestTrue(TEXT("Terminal target receives one base hit"),FMath::IsNearlyEqual(Far->Health,99850.f,.1f));
    auto* Late=W.Enemy(FVector(650,0,0));D->TickEvolutionEvents(.8f);
    TestEqual(TEXT("Ebb cannot select an enemy absent from the committed original hits"),Late->Health,100000.f);
    TestTrue(TEXT("Ebb repeats each captured hit once"),FMath::IsNearlyEqual(Far->Health,99775.f,.1f));

    W.Reset();W.Give(TEXT("SacredGround"));float Before=0;
    for(int32 I=0;I<20;++I)Before+=W.Enemy(FVector(I*3,0,0))->Health;
    D->BeginMotionPower(TEXT("SacredGround"),FVector::ZeroVector,FVector::ZeroVector,190,3000);
    D->TickMotionPowers(.2f);float After=0;for(ARogueEnemy* E:M->Enemies)After+=E->Health;
    TestTrue(TEXT("Sanctuary divides one 4500 damage budget among twenty targets"),FMath::IsNearlyEqual(Before-After,4500.f,.5f));

    W.Reset();W.Give(TEXT("StolenTime"));auto* RiftVictim=W.Enemy(FVector(180,0,0));
    D->BeginMotionPower(TEXT("StolenTime"),FVector::ZeroVector,FVector(180,0,0),220,100,.7f);
    D->TickMotionPowers(.2f);TestEqual(TEXT("Unarmed rift cannot damage"),RiftVictim->Health,100000.f);
    M->Hero->SetActorLocation(FVector(180,0,0));D->TickMotionPowers(.3f);
    TestTrue(TEXT("Deliberate armed contact discharges 300 damage without an extra expiry hit"),FMath::IsNearlyEqual(RiftVictim->Health,99700.f,.1f));
    D->TickMotionPowers(4.f);TestEqual(TEXT("Consumed rift cannot expire a second time"),RiftVictim->Health,99700.f);

    W.Reset();W.Give(TEXT("EternalWinter"));auto* HailVictim=W.Enemy(FVector(350,0,0));
    D->BeginMotionPower(TEXT("EternalWinter"),FVector::ZeroVector,FVector::ZeroVector,180,500,.75f);
    D->TickMotionPowers(.59f);TestEqual(TEXT("Minimum ice charge prevents instant release"),HailVictim->Health,100000.f);
    D->TickMotionPowers(.6f);TestTrue(TEXT("Stationary player releases without movement jitter"),D->MotionPowers.Num()==1&&D->MotionPowers[0].bReleased);
    D->TickMotionPowers(.5f);TestTrue(TEXT("Three visual ice masses share one 750 damage impact"),FMath::IsNearlyEqual(HailVictim->Health,99250.f,.1f));
    D->BeginMotionPower(TEXT("EternalWinter"),FVector::ZeroVector,FVector::ZeroVector,180,500,.75f);
    for(int32 I=0;I<25;++I){M->Hero->SetActorLocation(FVector(I*10.f,0,0));D->TickMotionPowers(.1f);}
    TestTrue(TEXT("Continuously moving player releases on timeout"),D->MotionPowers.Num()==1&&D->MotionPowers[0].bReleased);

    W.Reset();W.Give(TEXT("IonSparks"));auto* From=W.Enemy(FVector(50,0,0));auto* Destination=W.Enemy(FVector(300,0,0));
    D->OnPrimaryHit(From,100,true);TestEqual(TEXT("Spark starts in flight"),Destination->Health,100000.f);
    Destination->bDead=true;D->TickMotionPowers(1.f);TestEqual(TEXT("Released spark never damages a dead target"),Destination->Health,100000.f);

    W.Reset();W.Give(TEXT("Riptide"));auto* LanceVictim=W.Enemy(FVector(300,0,0));
    D->OnPrimaryVolley(FVector::ForwardVector,4);TestEqual(TEXT("Lance retains fifth-basic-attack trigger"),D->MotionPowers.Num(),0);
    D->OnPrimaryVolley(FVector::ForwardVector,5);TestEqual(TEXT("Fifth basic releases one lance"),D->MotionPowers.Num(),1);
    const FVector BeforePosition=D->MotionPowers[0].Position;M->Phase=ERoguePhase::Paused;D->TickMotionPowers(3.f);
    TestTrue(TEXT("Pause freezes actual projectile delivery"),D->MotionPowers[0].Position.Equals(BeforePosition));
    M->Phase=ERoguePhase::Playing;const FVector Shift(20000,30000,0);D->ApplyWorldOffset(Shift);LanceVictim->SetActorLocation(LanceVictim->GetActorLocation()+Shift);M->Hero->SetActorLocation(Shift);
    D->TickMotionPowers(1.f);TestTrue(TEXT("Rebased lane still hits its original world targets"),LanceVictim->Health<100000.f);
    D->BeginMotionPower(TEXT("Riptide"),Shift,Shift+FVector(600,0,0),32,100);D->Reset();
    TestEqual(TEXT("Run reset removes all committed deliveries"),D->MotionPowers.Num(),0);

    W.Reset();TArray<ARogueProjectile*> OrdinaryShots;
    for(int32 I=0;I<384;++I)OrdinaryShots.Add(W.World->SpawnActor<ARogueProjectile>());
    TestNull(TEXT("Ordinary shots retain their existing allocation ceiling"),ARogueProjectile::SpawnBounded(W.World,FVector::ZeroVector));
    W.Give(TEXT("WildHunt"));W.Give(TEXT("DivineReprisal"));D->OnPrimaryVolley(FVector::ForwardVector,12);
    int32 HuntShots=0,ReprisalShots=0;
    for(TActorIterator<ARogueProjectile> It(W.World);It;++It)
    {HuntShots+=It->GetDamageSource()==TEXT("Power.WildHunt");ReprisalShots+=It->GetDamageSource()==TEXT("Power.DivineReprisal");}
    TestEqual(TEXT("Earned Wild Hunt releases all five shots even when ordinary allocation is full"),HuntShots,5);
    TestEqual(TEXT("Earned Divine Reprisal releases both shots even when ordinary allocation is full"),ReprisalShots,2);
    for(auto* Shot:OrdinaryShots)Shot->Destroy();
    TestNotNull(TEXT("Independent power shots do not occupy the ordinary weapon/enemy allowance"),ARogueProjectile::SpawnBounded(W.World,FVector::ZeroVector));
    for(TActorIterator<ARogueProjectile> It(W.World);It;++It)It->Destroy();

    W.Reset();auto* Arena=W.World->SpawnActor<ARogueArena>();Arena->SetSanctuary(true);
    const FVector LaneStart(0,-35,0),LaneEnd(450,-35,0);
    TestFalse(TEXT("Committed terrain fixture crosses a solid column"),ARogueHero::HasClearMeleePath(M,LaneStart,LaneEnd,8.f));
    W.Give(TEXT("TidalWave"));auto* BehindColumn=W.Enemy(LaneEnd);
    D->BeginMotionPower(TEXT("TidalWave"),LaneStart,LaneEnd,20.f,100.f);D->TickMotionPowers(2.f);
    TestEqual(TEXT("A long wave frame stops at terrain without damaging enemies behind it"),BehindColumn->Health,100000.f);
    TestTrue(TEXT("Blocked waves consume their delivery rather than crossing next frame"),D->MotionPowers.IsEmpty());
    W.Give(TEXT("IonSparks"));D->BeginMotionPower(TEXT("IonSparks"),LaneStart,LaneEnd,24.f,100.f);D->MotionPowers.Last().Target=BehindColumn;D->TickMotionPowers(2.f);
    TestTrue(TEXT("Blocked spark travel cancels its captured strike"),BehindColumn->Health==100000.f&&D->MotionPowers.IsEmpty());
    return true;
}
#endif
