#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueGameMode.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWarningSigil.h"
#include "RogueDunesAnimation.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueVFX.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEnemyCloseMeleeTest,
    "ProjectRogue.Combat.AllEnemiesCloseMeleeCommitReleaseAndProtection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEnemyCloseMeleeTest::RunTest(const FString&)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Close-melee world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
    const auto ResetHero=[&](FVector Position=FVector(25,0,0))
    {Hero->ResetForRun();Hero->Stats.MaxHealth=Hero->Health=10000.f;Hero->SetActorLocation(Position);Mode->Phase=ERoguePhase::Playing;Mode->bVictoryPending=false;};
    const auto Spawn=[&](int32 Kind)
    {
        ResetHero();Mode->RunTime+=10.f;
        auto* E=World->SpawnActor<ARogueEnemy>(FVector::ZeroVector,FRotator::ZeroRotator);E->Initialize(Kind,1.f);Mode->Enemies.Add(E);
        E->AttackCountdown=1000.f;E->MoveSpeed=0.f;
        E->WardenRecoveryRemaining=E->DunesRecoveryRemaining=E->MinibossRecoveryRemaining=0.f;
        return E;
    };
    const auto Contact=[&](ARogueEnemy* E,float Dt)
    {FVector Movement=FVector::ForwardVector;E->TickCloseMelee(Dt,Movement);return Movement;};
    const auto Clear=[&](ARogueEnemy* E){E->Destroy();Mode->Enemies.Reset();};

    for(int32 Kind=0;Kind<=ARogueEnemy::TalosKind;++Kind)
    {
        auto* E=Spawn(Kind);const float Before=Hero->Health;const float SpecialClock=E->AttackCountdown;
        E->Tick(0.f);E->UpdateDunesArt(0.f);
        TestTrue(*FString::Printf(TEXT("Kind %d hits on its first contact update with zero anticipation"),Kind),Hero->Health<Before);
        TestEqual(TEXT("Contact begins directly on the impact phase"),E->GetCloseMeleePhase(),2);
        TestEqual(TEXT("Contact does not borrow the special countdown"),E->AttackCountdown,SpecialClock);
        TestTrue(TEXT("Immediate contact creates no anticipation warning or shared cast"),E->TelegraphRemaining==0.f&&E->AttackWarnings.IsEmpty());
        TestEqual(TEXT("A standalone close hit has a compatible attack visual"),E->GetCloseMeleeVisualPhase(),2);
        if(Kind==2||Kind==7||Kind==11)
            TestTrue(TEXT("Shores caster contact shows its authored strike pose immediately"),E->DunesArt->IsVisible()&&!E->Sprite->IsVisible()&&E->GetDunesVisualPose()==2);
        else if(ARogueEnemy::IsDunesKind(Kind))
        {
            const auto* Sheet=RogueDunesAnimation::Sheet(E->DunesArtName);
            TestTrue(TEXT("The desert body uses its authored immediate strike pose"),E->DunesArt&&E->DunesArt->IsVisible()&&E->bDunesHasArt&&Sheet&&Sheet->Count>=16&&
                (E->GetDunesVisualPose()==6||E->GetDunesVisualPose()==12));
        }
        else if(const auto* Profile=E->Sprite->GetAnimationProfile())
            TestTrue(TEXT("The Shores body uses an authored attack clip"),Profile->FindClip(ERogueAnimationState::Attack)!=nullptr);
        else AddError(FString::Printf(TEXT("Shores kind %d is missing its expected sprite animation profile"),Kind));
        const float Cooldown=E->CloseMeleeCooldownRemaining;
        Mode->Phase=ERoguePhase::Paused;E->Tick(3.f);
        TestEqual(TEXT("Pause freezes the independent contact cooldown"),E->CloseMeleeCooldownRemaining,Cooldown);Mode->Phase=ERoguePhase::Playing;
        ResetHero();const float Protected=Hero->Health;Contact(E,.1f);
        TestEqual(TEXT("The same contact cannot deal repeated frame damage after immunity resets"),Hero->Health,Protected);
        Contact(E,Cooldown-.11f);TestEqual(TEXT("The original cadence blocks another strike before expiry"),Hero->Health,Protected);
        Contact(E,.02f);TestTrue(TEXT("Contact becomes available when its original cooldown expires"),Hero->Health<Protected);
        TestEqual(TEXT("Ordinary and shield cadence is 1.4s; elite and boss cadence is 1.8s"),E->CloseMeleeCooldownRemaining,
            ARogueEnemy::IsEliteKind(Kind)||ARogueEnemy::IsMajorBossKind(Kind)?1.8f:1.4f);
        const float AfterHit=E->CloseMeleeCooldownRemaining;E->CancelSpecialAttack();
        TestEqual(TEXT("Cancelling a special cannot reset or refill contact cadence"),E->CloseMeleeCooldownRemaining,AfterHit);
        E->bDead=true;TestEqual(TEXT("Death removes the contact pose"),E->GetCloseMeleePhase(),0);Clear(E);
    }

    // Start real production casts at distance, then enter contact. Existing
    // warning identity, aim and attack animation must survive the immediate hit.
    for(int32 Kind:{2,7,11,5,ARogueEnemy::EmberLamiaKind,ARogueEnemy::SandboundShadeKind,ARogueEnemy::TalosKind})
    {
        auto* E=Spawn(Kind);ResetHero(FVector(Kind==ARogueEnemy::SandboundShadeKind?300.f:400.f,0,0));E->AttackCountdown=0.f;E->Tick(0.f);
        if(TestTrue(*FString::Printf(TEXT("Kind %d fixture begins an actual ranged or boss cast"),Kind),E->TelegraphRemaining>0.f))
        {
            E->Sprite->AdvanceAnimation(.1f);
            const float Warning=E->TelegraphRemaining;const FVector Target=E->TelegraphTarget;
            const int32 Serial=E->WarningCastSerial,Frame=E->Sprite->GetFrameIndex(),WarningCount=E->AttackWarnings.Num();
            ResetHero();const float Before=Hero->Health;E->Tick(0.f);E->UpdateDunesArt(0.f);
            TestTrue(TEXT("An ongoing cast cannot postpone contact damage"),Hero->Health<Before&&E->GetCloseMeleePhase()==2);
            TestTrue(TEXT("Contact preserves cast timing, identity, targeting and warning actors"),E->TelegraphRemaining==Warning&&E->WarningCastSerial==Serial&&E->TelegraphTarget.Equals(Target)&&E->AttackWarnings.Num()==WarningCount);
            TestTrue(TEXT("Contact preserves the caster's body animation"),E->GetCloseMeleeVisualPhase()==0&&E->Sprite->GetFrameIndex()==Frame);
            if(Kind==2||Kind==7||Kind==11)TestTrue(TEXT("Ongoing Shores casts retain their original sprite"),E->Sprite->IsVisible()&&!E->DunesArt->IsVisible());
            E->Tick(.05f);TestTrue(TEXT("The original cast continues while contact is recovering"),E->TelegraphRemaining<Warning&&E->TelegraphRemaining>0.f);
            const float Cooling=E->CloseMeleeCooldownRemaining;E->BeginWarningCast();
            TestEqual(TEXT("A main cast cannot refresh the independent melee cooldown"),E->CloseMeleeCooldownRemaining,Cooling);
        }
        Clear(E);
    }

    // Already-launched attacks, charge motion, and exposed recovery never gate
    // contact. These channel snapshots must remain untouched by its own update.
    for(int32 State=0;State<3;++State)
    {
        auto* E=Spawn(State==0?ARogueEnemy::TalosKind:State==1?3:5);
        AActor* Shot=nullptr;
        if(State==0){Shot=World->SpawnActor<AActor>();E->DunesProjectiles.Add(Shot);E->DunesActiveRemaining=.8f;}
        else if(State==1){E->ChargeRemaining=.8f;E->ChargeDirection=FVector::RightVector;}
        else E->WardenRecoveryRemaining=2.f;
        const float Before=Hero->Health;Contact(E,0.f);
        TestTrue(TEXT("Active special, charge and boss recovery each permit immediate contact"),Hero->Health<Before);
        TestTrue(TEXT("Contact does not take movement ownership from another action"),Contact(E,0.f).Equals(FVector::ForwardVector));
        TestEqual(TEXT("Overlapping contact never replaces a primary action's pose"),E->GetCloseMeleeVisualPhase(),0);
        if(State==0)TestTrue(TEXT("Launched special shots and active time remain intact"),IsValid(Shot)&&!Shot->IsActorBeingDestroyed()&&E->DunesActiveRemaining==.8f&&E->DunesProjectiles.Num()==1);
        if(State==1)TestTrue(TEXT("Charge direction and remaining duration remain intact"),E->ChargeRemaining==.8f&&E->ChargeDirection.Equals(FVector::RightVector));
        if(State==2)TestEqual(TEXT("Boss recovery keeps its independent timing"),E->WardenRecoveryRemaining,2.f);
        if(Shot)Shot->Destroy();Clear(E);
    }
    for(int32 Kind:{0,ARogueEnemy::ShieldSkeletonKind,ARogueEnemy::TalosKind})
    {
        auto* E=Spawn(Kind);Hero->TryDodge();TestTrue(TEXT("The protection fixture has actual dodge immunity"),Hero->HasDodgeInvulnerability());
        const float Before=Hero->Health;Contact(E,0.f);
        TestEqual(TEXT("Dodge immunity prevents immediate contact damage"),Hero->Health,Before);
        ResetHero();Contact(E,.1f);TestEqual(TEXT("An immune contact still consumes its attack cooldown"),Hero->Health,Before);
        E->CloseMeleeCooldownRemaining=0.f;ResetHero(FVector(1000,0,0));Contact(E,0.f);
        TestEqual(TEXT("Contact never hits outside its real reach"),Hero->Health,Before);
        ResetHero();auto* Terrain=World->SpawnActor<ARogueArena>();Terrain->bSanctuary=true;Terrain->SanctuaryBlockers.Reset();
        Terrain->SanctuaryBlockers.Add({FVector2D(12,0),5.f,true});
        Contact(E,0.f);TestEqual(TEXT("Solid terrain blocks contact before it can hit"),Hero->Health,Before);
        TestEqual(TEXT("Blocked contact does not consume a cooldown"),E->CloseMeleeCooldownRemaining,0.f);
        Terrain->Destroy();Clear(E);
    }

    auto* E=Spawn(0);Contact(E,0.f);const FVector Origin=E->CloseMeleeOrigin,Aim=E->CloseMeleeAim,Shift(32768,-16384,0);
    E->ApplyWorldOffset(Shift,true);Hero->SetActorLocation(Hero->GetActorLocation()+Shift);
    TestTrue(TEXT("Rebasing shifts the independent hit origin without changing aim"),E->CloseMeleeOrigin.Equals(Origin+Shift)&&E->CloseMeleeAim.Equals(Aim));Clear(E);

    auto* Archer=Spawn(7);FRogueSummonRequest Request;Request.SourceId=TEXT("Test.CloseMeleeAim");
    Mode->Summons->SummonBurst(Request,1);ARogueSummon* Ally=nullptr;
    for(const auto& Ref:Mode->Summons->GetPool())if(Ref&&Ref->IsActive()){Ally=Ref.Get();break;}
    if(TestNotNull(TEXT("Nearby summon target exists"),Ally))
    {
        Ally->SetActorLocation(FVector(-20,0,0));const float Before=Hero->Health;Archer->Tick(0.f);
        TestTrue(TEXT("Immediate contact aims at the nearer summon"),Archer->CloseMeleeAim.Equals(-FVector::ForwardVector));
        TestEqual(TEXT("A nearer summon receives the strike instead of the player"),Hero->Health,Before);
    }
    Clear(Archer);Mode->Summons->Reset();
    auto* Ring=Spawn(ARogueEnemy::ShieldSkeletonKind);
    Ring->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,FVector::ZeroVector,FVector::ForwardVector,0,12,100.f);
    const float BeforeRing=Hero->Health;Contact(Ring,0.f);
    TestTrue(TEXT("Intact formation shields retain immediate contact without ground decals"),Hero->Health<BeforeRing&&Ring->GetCloseMeleePhase()==2&&Ring->AttackWarnings.IsEmpty()&&Ring->BlocksPlayerMovement());
    return true;
}
#endif
