#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueProjectile.h"
#include "RogueRunReport.h"
#include "RogueVFX.h"
#include "RogueArena.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSummonReleaseLifecycleTest,
    "ProjectRogue.Combat.SummonReleaseSurvivesTargetDeathAndPoolReuse",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSummonReleaseLifecycleTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    ARogueGameMode* Game=World->GetAuthGameMode<ARogueGameMode>();
    ARogueHero* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    if(!Game||!Hero)return false;
    Game->Hero=Hero;Game->Progression=URogueProgression::CreateTransientProfile(GI);Game->StartRun();
    for(TActorIterator<ARogueArena> It(World);It;++It)It->SetSanctuary(true);
    Hero->SetActorLocation(FVector::ZeroVector);
    auto* VFX=ARogueVFXSystem::Get(Game);
    const auto Clear=[&]()
    {
        Game->Summons->Reset();
        const auto Bodies=Game->Enemies;for(ARogueEnemy* Body:Bodies)if(IsValid(Body))Body->Destroy();Game->Enemies.Reset();
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())It->Destroy();
        VFX->Reset();Game->RunReport->BeginRun(Game);
    };
    const auto EnemyAt=[&](FVector Position,float Health)
    {
        ARogueEnemy* Body=Game->SpawnEnemy(0,&Position);
        if(Body){Body->Health=Body->MaxHealth=Health;Body->SetActorTickEnabled(false);}
        return Body;
    };
    const auto Spawn=[&](ERogueSummonKind Kind,FVector Position)
    {
        FRogueSummonRequest Request;Request.Kind=Kind;Request.SourceId=Kind==ERogueSummonKind::AlphaWolf?TEXT("AlphaPack"):TEXT("AsphodelLegion");
        Request.Damage=40.f;Request.MoveSpeed=0.f;Request.AttackRange=85.f;
        if(Game->Summons->SummonBurst(Request,1)!=1)return static_cast<ARogueSummon*>(nullptr);
        for(ARogueSummon* Ally:Game->Summons->GetPool())if(Ally->IsActive()&&Ally->Target.IsExplicitlyNull())
        {Ally->SetActorLocation(Position);Ally->SetActorTickEnabled(false);return Ally;}
        return static_cast<ARogueSummon*>(nullptr);
    };
    const auto Arm=[&](ARogueSummon* Ally,ARogueEnemy* Target)
    {
        Ally->Target=Target;Ally->TargetRemaining=10.f;Ally->AttackRemaining=0.f;Ally->Tick(.001f);
        return Ally->WindupRemaining>0.f&&Ally->Sprite->GetAnimationState()==ERogueAnimationState::Attack;
    };
    const auto DamageFor=[&](FName Source)
    {
        const auto* Entry=Game->RunReport->GetSummary().Damage.FindByPredicate([Source](const auto& Row){return Row.SourceId==Source;});
        return Entry?Entry->Damage:0.;
    };

    // Two actual windups share a target. The first bite runs the normal death,
    // reward and attribution callbacks; corpse cleanup invalidates the second.
    ARogueEnemy* Victim=EnemyAt(FVector(60,0,0),10.f);
    ARogueEnemy* Survivor=EnemyAt(FVector(110,0,0),1000.f);
    ARogueSummon* Second=Spawn(ERogueSummonKind::AlphaWolf,FVector::ZeroVector);
    if(!Victim||!Survivor||!Second)return false;
    TestTrue(TEXT("Second wolf commits a real attack before the shared victim dies"),Arm(Second,Victim));
    ARogueSummon* First=Spawn(ERogueSummonKind::AlphaWolf,FVector(60,-20,0));
    if(!First)return false;
    TestTrue(TEXT("First wolf commits its lethal bite"),Arm(First,Victim));
    const int32 Kills=Game->Kills;const FVector LethalPosition=Victim->GetActorLocation();VFX->Reset();
    First->Tick(First->WindupRemaining+.001f);
    TestTrue(TEXT("Real lethal bite uses the ordinary single enemy-death reward path"),Victim->bDead&&Game->Kills==Kills+1);
    TestEqual(TEXT("Lethal bite attribution records remaining health, not overkill"),DamageFor(TEXT("Summon.AlphaPack")),10.);
    TestEqual(TEXT("The first wolf's committed angle leaves the other enemy intact"),Survivor->Health,1000.f);
    bool PositionedBite=false;
    for(const auto& Sprite:VFX->GetActiveSprites())if(Sprite.VisualId==TEXT("WolfBite"))
        PositionedBite|=FVector::DistSquared2D(Sprite.Position,LethalPosition)<.01;
    TestTrue(TEXT("Lethal contact feedback retains the actual victim position"),PositionedBite);
    Victim->Tick(Victim->Sprite->GetAnimationDuration(ERogueAnimationState::Death)+.3f);
    TestTrue(TEXT("Normal corpse cleanup invalidates a target during the other wolf's windup"),Victim->IsActorBeingDestroyed()&&!Second->Target.IsValid()&&Second->WindupRemaining>0.f);
    Second->Tick(Second->WindupRemaining+.001f);
    TestEqual(TEXT("A lost target does not cancel a committed wolf cone against a valid secondary enemy"),Survivor->Health,960.f);
    TestEqual(TEXT("A vanished target cannot duplicate the previous death reward"),Game->Kills,Kills+1);

    // The formerly unconditional bite-position read also ran for non-wolf melee.
    for(ERogueSummonKind Kind:{ERogueSummonKind::SkeletonWarrior,ERogueSummonKind::GraveCaptain,ERogueSummonKind::Ghost})
    {
        Clear();Victim=EnemyAt(FVector(50,0,0),10.f);Survivor=EnemyAt(FVector(80,10,0),1000.f);
        ARogueSummon* Ally=Spawn(Kind,FVector::ZeroVector);if(!Victim||!Survivor||!Ally)return false;
        TestTrue(TEXT("Non-wolf ally commits a real attack"),Arm(Ally,Victim));
        Victim->TakeHit(100.f,true,0.f,false,TEXT("Weapon.Spear"));
        Victim->Tick(Victim->Sprite->GetAnimationDuration(ERogueAnimationState::Death)+.3f);
        TestTrue(TEXT("Non-wolf fixture loses the weak target through actual death cleanup"),!Ally->Target.IsValid());
        Ally->Tick(Ally->WindupRemaining+.001f);
        const float Expected=Kind==ERogueSummonKind::Ghost?956.f:960.f;
        TestTrue(TEXT("Committed non-wolf melee still hits a live secondary victim exactly once"),FMath::IsNearlyEqual(Survivor->Health,Expected,.01f));
    }

    Clear();Victim=EnemyAt(FVector(60,0,0),1000.f);ARogueSummon* Ally=Spawn(ERogueSummonKind::AlphaWolf,FVector::ZeroVector);
    if(!Victim||!Ally)return false;
    TestTrue(TEXT("Wolf starts a windup before explicit target clearing"),Arm(Ally,Victim));
    Ally->Target.Reset();Ally->Tick(Ally->WindupRemaining+.001f);
    TestEqual(TEXT("Explicit target clearing retains the committed cone and one hit"),Victim->Health,960.f);

    Clear();Victim=EnemyAt(FVector(60,0,0),1000.f);Ally=Spawn(ERogueSummonKind::SkeletonArcher,FVector::ZeroVector);
    if(!Victim||!Ally)return false;
    TestTrue(TEXT("Archer starts a real aimed windup"),Arm(Ally,Victim));
    Ally->Target.Reset();Ally->Tick(Ally->WindupRemaining+.001f);
    int32 Shots=0;for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())++Shots;
    TestEqual(TEXT("A missing archer target still prevents an unaimed projectile"),Shots,0);
    TestEqual(TEXT("Archer target-loss handling cannot become an area melee attack"),Victim->Health,1000.f);

    Clear();Victim=EnemyAt(FVector(60,0,0),1000.f);Ally=Spawn(ERogueSummonKind::AlphaWolf,FVector::ZeroVector);
    if(!Victim||!Ally)return false;
    TestTrue(TEXT("Pool fixture begins with an actual pending wolf attack"),Arm(Ally,Victim));
    const float OldWindup=Ally->WindupRemaining;
    Game->Summons->Reset();Ally->Tick(OldWindup+.001f);
    TestTrue(TEXT("Returning to the pool clears the target and cancels the pending release"),!Ally->IsActive()&&!Ally->Target.IsValid()&&Ally->WindupRemaining==0.f&&Victim->Health==1000.f);
    ARogueSummon* Reused=Spawn(ERogueSummonKind::GraveCaptain,FVector::ZeroVector);
    TestTrue(TEXT("The director reuses the same pooled body for another summon role"),Reused==Ally&&Reused->GetKind()==ERogueSummonKind::GraveCaptain);
    if(!Reused)return false;
    Reused->Tick(FMath::Min(.1f,OldWindup));
    TestEqual(TEXT("A pooled wolf windup cannot leak into the new captain's attack"),Victim->Health,1000.f);
    Survivor=EnemyAt(FVector(-60,0,0),1000.f);if(!Survivor)return false;
    TestTrue(TEXT("Reused ally commits a new attack in the opposite direction"),Arm(Reused,Survivor));
    Reused->Tick(Reused->WindupRemaining+.001f);
    TestTrue(TEXT("Pool reuse preserves only the new committed aim and damage"),Survivor->Health==960.f&&Victim->Health==1000.f);
    TestFalse(TEXT("Crash regression is isolated from player saves"),Game->Progression->IsPersistentProfile());
    return true;
}
#endif
