#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemy.h"
#include "RogueDunesBolt.h"
#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueWardenPatterns.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueProjectilePersistenceTest,
    "ProjectRogue.Combat.ReleasedProjectilesOutliveSources",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueProjectilePersistenceTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated projectile lifecycle world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    if(!Mode||!Hero)return false;
    // GameMode::BeginPlay creates a sanctuary even in a bare test world. Its
    // fixed +/-590 bounds do not move when individual actors are rebased, so
    // keep lifecycle checks terrain-free; the cover case adds its own arena.
    for(TActorIterator<ARogueArena> Terrain(World);Terrain;++Terrain)Terrain->Destroy();
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
    Mode->Phase=ERoguePhase::Playing;Mode->bInSanctuary=false;Mode->bVictoryPending=false;
    // A preview death still runs the real enemy Die/EndPlay cancellation, but
    // deliberately bypasses encounter completion. Victory is exercised below.
    Mode->bArtPreview=true;Mode->Divinity=nullptr;Mode->Expedition=nullptr;
    Mode->RunReport=NewObject<URogueRunReport>(Mode);Mode->RunReport->BeginRun(Mode);
    const auto ResetHero=[&](FVector Position)
    {
        Hero->SetActorLocation(Position);Hero->Stats=FRogueStats();Hero->Stats.MaxHealth=Hero->Health=10000.f;
        Hero->InvulnerabilityRemaining=Hero->DodgeInvulnerabilityRemaining=Hero->AbsorbRemaining=Hero->GravehideRemaining=0.f;
    };
    const auto SpawnEnemy=[&](int32 Kind)
    {
        auto* Enemy=World->SpawnActor<ARogueEnemy>();Enemy->Initialize(Kind,1.f);Enemy->ContactDamage=10.f;
        Enemy->AttackCountdown=0.f;Enemy->DunesRecoveryRemaining=Enemy->WardenRecoveryRemaining=0.f;
        Mode->Enemies.Add(Enemy);return Enemy;
    };
    const auto Shots=[&]()
    {
        TArray<AActor*> Result;
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())Result.Add(*It);
        for(TActorIterator<ARogueDunesBolt> It(World);It;++It)if(!It->IsActorBeingDestroyed())Result.Add(*It);
        return Result;
    };
    const auto BeginCast=[&](ARogueEnemy* Enemy)
    {
        if(Enemy->Kind==5)Enemy->BeginWardenWarning(RogueWardenPatterns::AimedBurst,Hero->GetActorLocation()-Enemy->GetActorLocation());
        else if(ARogueEnemy::IsDunesKind(Enemy->Kind))Enemy->BeginDunesWarning();
        else
        {
            Enemy->TelegraphRemaining=.65f;Enemy->TelegraphTarget=Hero->GetActorLocation();Enemy->BeginWarningCast();
            Enemy->AddProjectileWarning(FVector::ForwardVector,.65f,FLinearColor::Red);
        }
    };
    // Exercise the real release paths for ordinary casters, both Dunes elites,
    // and the final boss; cover death animation and immediate actor destruction.
    for(int32 Kind:{2,ARogueEnemy::EmberLamiaKind,ARogueEnemy::SpearCommanderKind,ARogueEnemy::EliteLamiaKind,5})
    for(bool DestroySource:{false,true})
    {
        Mode->ClearRunActors();ResetHero(FVector(320,0,0));auto* Enemy=SpawnEnemy(Kind);BeginCast(Enemy);
        if(!TestTrue(TEXT("Source has an actual committed cast"),Enemy->TelegraphRemaining>0.f))return false;
        Enemy->Tick(Enemy->TelegraphRemaining+.01f);
        const auto Released=Shots();
        if(!TestTrue(*FString::Printf(TEXT("Kind %d releases a real projectile before source removal"),Kind),Released.Num()>0))return false;
        auto* Shot=Released[0];auto* Ordinary=Cast<ARogueProjectile>(Shot);auto* Curved=Cast<ARogueDunesBolt>(Shot);
        const float CapturedDamage=Ordinary?Ordinary->Damage:Curved->Damage;
        const FName CapturedSource=Ordinary?Ordinary->GetDamageSource():Curved->SourceId;
        TestTrue(TEXT("Release captures meaningful damage and attribution"),CapturedDamage>0.f&&!CapturedSource.IsNone());
        Enemy->ContactDamage=999.f;
        if(DestroySource)Enemy->Destroy();else Enemy->Die(true);
        TestFalse(TEXT("Source loss does not trigger victory in the continuing-run fixture"),Mode->bVictoryPending);
        TestFalse(TEXT("Released shot survives source death or destruction"),Shot->IsActorBeingDestroyed());
        ResetHero(FVector(2000,2000,0));const FVector Before=Shot->GetActorLocation();Shot->Tick(.05f);
        TestTrue(TEXT("Released shot keeps travelling after source loss"),!Shot->IsActorBeingDestroyed()&&!Shot->GetActorLocation().Equals(Before,.01f));
        const FVector Target=Ordinary?Shot->GetActorLocation()+Ordinary->Velocity*.15f:
            ARogueDunesBolt::CurvePoint(Curved->Start,Curved->Direction,Curved->Curvature,Curved->Age+.15f);
        ResetHero(Target);const float HealthBefore=Hero->Health;Shot->Tick(.2f);
        TestTrue(TEXT("Independent shot still hits and is consumed on impact"),Shot->IsActorBeingDestroyed());
        TestTrue(TEXT("Impact uses damage captured at release, not the changed or dead caster"),FMath::IsNearlyEqual(HealthBefore-Hero->Health,CapturedDamage,.01f));
        const auto& Hits=Mode->RunReport->GetSummary().RecentHits;
        TestTrue(TEXT("Posthumous damage retains the original source in the report"),!Hits.IsEmpty()&&Hits.Last().SourceId==CapturedSource&&FMath::IsNearlyEqual(Hits.Last().Damage,CapturedDamage,.01f));
    }
    for(int32 Kind:{2,ARogueEnemy::EmberLamiaKind,ARogueEnemy::EliteLamiaKind,5})
    {
        Mode->ClearRunActors();ResetHero(FVector(320,0,0));auto* Enemy=SpawnEnemy(Kind);BeginCast(Enemy);
        TestTrue(TEXT("Unreleased fixture is still in windup"),Enemy->TelegraphRemaining>0.f&&Shots().IsEmpty());
        Enemy->Die(true);Enemy->Tick(2.f);
        TestTrue(TEXT("Dying during windup cancels future projectile releases"),Shots().IsEmpty()&&Enemy->TelegraphRemaining==0.f&&Enemy->AttackWarnings.IsEmpty());
    }

    Mode->ClearRunActors();ResetHero(FVector(2000,2000,0));
    auto* DeadTarget=SpawnEnemy(0);DeadTarget->SetActorLocation(FVector(200,160,0));
    auto* Friendly=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);
    if(!TestNotNull(TEXT("Friendly projectile fixture"),Friendly))return false;
    Friendly->Initialize(FVector::ForwardVector,10.f,0,false,300.f);Friendly->ChainTarget=DeadTarget;
    DeadTarget->Die(true);DeadTarget->Destroy();Friendly->Tick(.1f);
    TestTrue(TEXT("Losing a chain target preserves the last flight direction"),!Friendly->IsActorBeingDestroyed()&&Friendly->GetActorLocation().Equals(FVector(30,0,0),.01f));
    auto* NextTarget=SpawnEnemy(0);NextTarget->SetActorLocation(FVector(120,0,0));const float EnemyHealth=NextTarget->Health;
    Friendly->Tick(.4f);TestTrue(TEXT("A friendly shot can hit another enemy after its intended target dies"),Friendly->IsActorBeingDestroyed()&&NextTarget->Health<EnemyHealth);

    Mode->ClearRunActors();ResetHero(FVector(2000,2000,0));auto* Caster=SpawnEnemy(ARogueEnemy::EmberLamiaKind);
    auto* Straight=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);Straight->Initialize(FVector::ForwardVector,10,0,true,300);
    auto* Curve=ARogueDunesBolt::Spawn(Caster,FVector(0,200,0),FVector::ForwardVector,85,10,TEXT("Enemy.EmberLamia.EmberWeave"));
    if(!TestNotNull(TEXT("Curved lifecycle fixture"),Curve))return false;
    Caster->Destroy();Mode->Phase=ERoguePhase::Paused;Straight->Tick(9);Curve->Tick(9);
    TestTrue(TEXT("Pause freezes surviving shots and their lifetime"),Straight->GetActorLocation().IsNearlyZero()&&Curve->Age==0.f&&Straight->RemainingLife==5.f);
    Mode->Phase=ERoguePhase::Playing;const FVector Shift(32768,-16384,0);
    Straight->ApplyWorldOffset(Shift,true);Curve->ApplyWorldOffset(Shift,true);Hero->ApplyWorldOffset(Shift,true);
    bool ClearRebasedCurve=true;
    for(int32 Segment=0;Segment<ARogueDunesBolt::Segments;++Segment)
        ClearRebasedCurve&=ARogueHero::HasClearMeleePath(Curve,
            ARogueDunesBolt::CurvePoint(Curve->Start,Curve->Direction,Curve->Curvature,Segment*ARogueDunesBolt::Duration/ARogueDunesBolt::Segments),
            ARogueDunesBolt::CurvePoint(Curve->Start,Curve->Direction,Curve->Curvature,(Segment+1)*ARogueDunesBolt::Duration/ARogueDunesBolt::Segments),ARogueDunesBolt::Radius);
    TestTrue(TEXT("Rebase and lifetime fixture leaves the complete curve unobstructed"),ClearRebasedCurve);
    Straight->Tick(.1f);Curve->Tick(.1f);
    TestTrue(TEXT("Rebased shots preserve their local captured flight"),Straight->GetActorLocation().Equals(Shift+FVector(30,0,0),.01f)&&
        Curve->GetActorLocation().Equals(ARogueDunesBolt::CurvePoint(Shift+FVector(0,200,0),FVector::ForwardVector,85,.1f),.01f));
    Straight->MaximumTravelDistance=75.f;Straight->Tick(.2f);
    TestTrue(TEXT("Caster-independent straight shots retain their travel limit"),Straight->IsActorBeingDestroyed()&&FMath::IsNearlyEqual(Straight->DistanceTraveled,75.f));
    Curve->Tick(5);TestTrue(TEXT("Caster-independent curved shots retain their duration"),Curve->IsActorBeingDestroyed()&&FMath::IsNearlyEqual(Curve->Age,ARogueDunesBolt::Duration));
    auto* Expiring=ARogueProjectile::SpawnBounded(World,Shift);Expiring->Initialize(FVector::ForwardVector,10,0,true,1.f);Expiring->RemainingLife=.01f;Expiring->Tick(.02f);
    TestTrue(TEXT("Straight shots also retain their time-based expiry"),Expiring->IsActorBeingDestroyed());

    Mode->ClearRunActors();ResetHero(FVector(100,0,0));Caster=SpawnEnemy(ARogueEnemy::EmberLamiaKind);
    Straight=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);Straight->Initialize(FVector::ForwardVector,10,0,true,300);
    Curve=ARogueDunesBolt::Spawn(Caster,FVector::ZeroVector,FVector::ForwardVector,0,10,TEXT("Enemy.EmberLamia.EmberWeave"));
    Caster->Die(true);Hero->DodgeInvulnerabilityRemaining=Hero->InvulnerabilityRemaining=1.f;
    Straight->Tick(.6f);Curve->Tick(.6f);
    TestTrue(TEXT("Dodging a posthumous shot does not consume it or damage the hero"),!Straight->IsActorBeingDestroyed()&&!Curve->IsActorBeingDestroyed()&&Hero->Health==10000.f);
    ResetHero(FVector(300,0,0));Straight->Tick(.5f);
    TestTrue(TEXT("Straight shot can hit normally after passing a dodge"),Straight->IsActorBeingDestroyed()&&Hero->Health==9990.f);
    ResetHero(FVector(300,0,0));Curve->Tick(.5f);
    TestTrue(TEXT("Curved shot can hit normally after passing a dodge"),Curve->IsActorBeingDestroyed()&&Hero->Health==9990.f);

    Mode->ClearRunActors();ResetHero(FVector::ZeroVector);Caster=SpawnEnemy(ARogueEnemy::EmberLamiaKind);
    auto* Terrain=World->SpawnActor<ARogueArena>();Terrain->SetSanctuary(true);
    const FVector Edge(520,500,0);
    TestFalse(TEXT("Terrain fixture crosses the sanctuary boundary"),ARogueHero::HasClearMeleePath(Caster,Edge,Edge+FVector(180,0,0),ARogueDunesBolt::Radius));
    Curve=ARogueDunesBolt::Spawn(Caster,Edge,FVector::ForwardVector,0,10,TEXT("Enemy.EmberLamia.EmberWeave"));Caster->Destroy();Curve->Tick(.6f);
    TestTrue(TEXT("Source death does not let curved shots pass through terrain"),Curve->IsActorBeingDestroyed());Terrain->Destroy();

    Mode->ClearRunActors();ResetHero(FVector(2000,2000,0));Caster=SpawnEnemy(ARogueEnemy::EmberLamiaKind);
    Curve=ARogueDunesBolt::Spawn(Caster,FVector::ZeroVector,FVector::ForwardVector,0,10,TEXT("Enemy.EmberLamia.EmberWeave"));
    Straight=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);Straight->Initialize(FVector::ForwardVector,10,0,true,300);
    Mode->ClearRunActors();
    TestTrue(TEXT("Run reset explicitly destroys both independent projectile families"),Curve->IsActorBeingDestroyed()&&Straight->IsActorBeingDestroyed()&&Shots().IsEmpty());
    Caster=SpawnEnemy(ARogueEnemy::EmberLamiaKind);
    Curve=ARogueDunesBolt::Spawn(Caster,FVector::ZeroVector,FVector::ForwardVector,0,10,TEXT("Enemy.EmberLamia.EmberWeave"));
    Straight=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);Straight->Initialize(FVector::ForwardVector,10,0,true,300);
    Friendly=ARogueProjectile::SpawnBounded(World,FVector(0,300,0));Friendly->Initialize(FVector::ForwardVector,10,0,false,300);
    Mode->InvokeOdynLightning();
    TestTrue(TEXT("Odyn's deliberate hostile clear removes both shot families and preserves allied shots"),Curve->IsActorBeingDestroyed()&&Straight->IsActorBeingDestroyed()&&!Friendly->IsActorBeingDestroyed());
    Mode->ClearRunActors();
    Caster=SpawnEnemy(ARogueEnemy::EmberLamiaKind);
    Curve=ARogueDunesBolt::Spawn(Caster,FVector::ZeroVector,FVector::ForwardVector,0,10,TEXT("Enemy.EmberLamia.EmberWeave"));
    Straight=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);Straight->Initialize(FVector::ForwardVector,10,0,true,300);
    Mode->BeginVictoryCollection(0);
    TestTrue(TEXT("Actual victory explicitly clears both hostile projectile families"),Mode->bVictoryPending&&Curve->IsActorBeingDestroyed()&&Straight->IsActorBeingDestroyed());
    return true;
}
#endif
