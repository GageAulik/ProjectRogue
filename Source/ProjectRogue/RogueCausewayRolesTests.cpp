#if WITH_DEV_AUTOMATION_TESTS
#include "RogueCausewayCombat.h"
#include "RogueEnemy.h"
#include "RogueDunesBolt.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueWarningSigil.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace
{
struct FCausewayRolesWorld
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;
    ARogueHero* Hero=nullptr;

    FCausewayRolesWorld()
    {
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false)
            .ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        Mode->EnemyArchetypes.SetNum(ARogueEnemy::AeacusKind+1);
        for(int32 Kind=RogueCausewayCombat::FirstKind;Kind<=RogueCausewayCombat::LastKind;++Kind)
            Mode->EnemyArchetypes[Kind]=RogueCausewayCombat::Archetype(Kind);
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=0.f;
        Reset();
    }

    ~FCausewayRolesWorld()
    {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}

    void ResetHero(FVector Position=FVector(230,0,0))
    {
        Mode->Phase=ERoguePhase::Playing;Mode->bVictoryPending=false;
        Hero->ResetForRun();Hero->Stats.MaxHealth=Hero->Health=10000.f;Hero->SetActorLocation(Position);
    }

    void Reset()
    {
        for(TActorIterator<ARogueEnemy> It(World);It;++It)It->Destroy();Mode->Enemies.Reset();
        for(TActorIterator<ARogueDunesBolt> It(World);It;++It)It->Destroy();
        for(TActorIterator<ARogueWarningSigil> It(World);It;++It)It->Destroy();
        ResetHero();
    }

    ARogueEnemy* Enemy(int32 Kind,FVector Position=FVector::ZeroVector)
    {
        auto* E=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
        E->Initialize(Kind,1.f);Mode->Enemies.Add(E);return E;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayRolesTest,
    "ProjectRogue.Causeway.CoordinationArmorAndAggressiveIdol",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayRolesTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    FCausewayRolesWorld W;

    // Priests no longer increase another enemy's damage, even while active.
    auto* Idol=W.Enemy(ARogueEnemy::MourningIdolKind);
    auto* Ally=W.Enemy(ARogueEnemy::OathboundHopliteKind,FVector(100,0,0));
    Ally->ContactDamage=100.f;Ally->MoveSpeed=0.f;Ally->AttackCountdown=1000.f;
    const auto ContactLoss=[&]()
    {
        W.ResetHero(Ally->GetActorLocation()+FVector(40,0,0));
        Ally->CloseMeleeCooldownRemaining=0.f;
        const float Before=W.Hero->Health;Ally->Tick(0.f);return Before-W.Hero->Health;
    };
    const float OrdinaryContact=ContactLoss();
    Idol->CausewayActiveRemaining=.3f;
    auto* SecondIdol=W.Enemy(ARogueEnemy::MourningIdolKind,FVector(0,80,0));SecondIdol->CausewayActiveRemaining=.3f;
    TestTrue(TEXT("Active nearby priests do not amplify another enemy's actual contact damage"),
        OrdinaryContact>0.f&&FMath::IsNearlyEqual(ContactLoss(),OrdinaryContact,.01f));
    Idol->TakeHit(1000000.f,false);SecondIdol->TakeHit(1000000.f,false);
    TestTrue(TEXT("Removing both priests leaves ordinary contact damage unchanged"),FMath::IsNearlyEqual(ContactLoss(),OrdinaryContact,.01f));
    ARogueArena* Terrain=nullptr;

    W.Reset();
    auto* Guard=W.Enemy(ARogueEnemy::OathboundHopliteKind);
    Guard->EliteFacing=FVector::ForwardVector;Guard->MaxHealth=10000.f;
    FRogueDamageHit Hit;Hit.Amount=100.f;Hit.Type=ERogueDamageType::Physical;
    Hit.SourceId=TEXT("Test.CausewayRoles");Hit.bAllowEcho=false;Hit.bAllowStatus=false;
    Hit.bAllowEquipmentProcs=false;Hit.bTypeBonusApplied=true;
    const auto DamageFrom=[&](ARogueEnemy* Target,FVector Origin,ERogueDamageType Type=ERogueDamageType::Physical)
    {
        Target->Health=Target->MaxHealth=10000.f;Hit.Type=Type;
        Target->TakeTypedHitFrom(Origin,Hit);return 10000.f-Target->Health;
    };
    const FVector Front(200,0,0),Rear(-200,0,0);
    const float OrdinaryFront=DamageFrom(Guard,Front),OrdinaryRear=DamageFrom(Guard,Rear);
    TestTrue(TEXT("An ordinary Hoplite takes thirty-five percent frontal physical damage"),
        FMath::IsNearlyEqual(OrdinaryFront,OrdinaryRear*.35f,.01f));
    auto* Marshal=W.Enemy(ARogueEnemy::PhalanxMarshalKind,FVector(0,200,0));
    TestTrue(TEXT("A nearby raised Marshal coordinates its Hoplite"),Guard->HasCausewayCoordinatedGuard());
    TestFalse(TEXT("A Marshal is never its own coordinated Hoplite"),Marshal->HasCausewayCoordinatedGuard());
    Terrain=W.World->SpawnActor<ARogueArena>();Terrain->bSanctuary=true;Terrain->SanctuaryBlockers.Reset();
    Terrain->SanctuaryBlockers.Add({FVector2D(0,100),30.f,true});
    TestFalse(TEXT("Solid terrain breaks the Marshal's coordination link"),Guard->HasCausewayCoordinatedGuard());
    TestTrue(TEXT("Blocked coordination leaves only the ordinary frontal guard"),
        FMath::IsNearlyEqual(DamageFrom(Guard,Front),OrdinaryFront,.01f));
    Terrain->Destroy();
    TestTrue(TEXT("Removing cover restores the raised Marshal's coordination"),Guard->HasCausewayCoordinatedGuard());
    TestTrue(TEXT("Coordinated frontal physical damage is twenty-one percent"),
        FMath::IsNearlyEqual(DamageFrom(Guard,Front),OrdinaryRear*.21f,.01f));
    TestTrue(TEXT("Coordination never protects the Hoplite's rear"),
        FMath::IsNearlyEqual(DamageFrom(Guard,Rear),OrdinaryRear,.01f));
    TestTrue(TEXT("Coordination never reduces frontal magic damage"),
        FMath::IsNearlyEqual(DamageFrom(Guard,Front,ERogueDamageType::Magic),100.f,.01f));
    Marshal->SetActorLocation(FVector(0,241,0));
    TestFalse(TEXT("Leaving the Marshal's radius removes coordination"),Guard->HasCausewayCoordinatedGuard());
    Marshal->SetActorLocation(FVector(0,240,0));
    TestTrue(TEXT("Coordination includes its authored radius boundary"),Guard->HasCausewayCoordinatedGuard());
    Marshal->CausewayRecoveryRemaining=1.f;
    TestFalse(TEXT("The Marshal's recovery drops coordination immediately"),Guard->HasCausewayCoordinatedGuard());
    TestTrue(TEXT("A recovering Marshal leaves the Hoplite's ordinary guard intact"),
        FMath::IsNearlyEqual(DamageFrom(Guard,Front),OrdinaryFront,.01f));
    Marshal->CausewayRecoveryRemaining=0.f;Guard->CausewayRecoveryRemaining=1.f;
    TestTrue(TEXT("Coordination cannot cover the Hoplite's own exposed recovery"),
        FMath::IsNearlyEqual(DamageFrom(Guard,Front),OrdinaryRear,.01f));

    W.Reset();
    auto* Titan=W.Enemy(ARogueEnemy::GatebreakerTitanKind);Titan->EliteFacing=FVector::ForwardVector;
    const float TitanRear=DamageFrom(Titan,Rear),TitanFront=DamageFrom(Titan,Front);
    TestTrue(TEXT("The Titan retains its twelve percent ordinary physical resistance"),FMath::IsNearlyEqual(TitanRear,88.f,.01f));
    TestTrue(TEXT("Idle frontal armor halves the Titan's remaining physical damage"),FMath::IsNearlyEqual(TitanFront,TitanRear*.5f,.01f));
    TestTrue(TEXT("The Titan's armor ends beyond seventy degrees"),
        FMath::IsNearlyEqual(DamageFrom(Titan,Front.RotateAngleAxis(71.f,FVector::UpVector)),TitanRear,.01f));
    TestTrue(TEXT("The Titan's armor does not reduce magic damage"),
        FMath::IsNearlyEqual(DamageFrom(Titan,Front,ERogueDamageType::Magic),100.f,.01f));
    if(!TestTrue(TEXT("The Titan starts its actual warned attack"),Titan->DebugBeginCausewayAttack(0)))return false;
    TestTrue(TEXT("The Titan's warning exposes its frontal armor"),FMath::IsNearlyEqual(DamageFrom(Titan,Front),TitanRear,.01f));
    Titan->Tick(Titan->TelegraphRemaining);
    TestTrue(TEXT("The Titan is in its actual active interval"),Titan->CausewayActiveRemaining>0.f);
    TestTrue(TEXT("The Titan's active attack remains exposed"),FMath::IsNearlyEqual(DamageFrom(Titan,Front),TitanRear,.01f));
    Titan->Tick(Titan->CausewayActiveRemaining);
    TestTrue(TEXT("The Titan enters its actual recovery"),Titan->CausewayRecoveryRemaining>0.f);
    TestTrue(TEXT("Recovery retains only ordinary physical resistance"),FMath::IsNearlyEqual(DamageFrom(Titan,Front),TitanRear,.01f));
    Titan->CausewayRecoveryRemaining=0.f;Titan->AttackCountdown=1000.f;
    W.ResetHero(FVector(40,0,0));Titan->Tick(0.f);
    TestTrue(TEXT("An immediate Titan close strike is an armor opening"),
        Titan->GetCloseMeleePhase()>0&&FMath::IsNearlyEqual(DamageFrom(Titan,Front),TitanRear,.01f));

    W.Reset();
    Idol=W.Enemy(ARogueEnemy::MourningIdolKind);Idol->AttackCountdown=0.f;
    W.ResetHero(FVector(6000,0,0));
    TestFalse(TEXT("The pursuit fixture starts genuinely outside the player's combat view"),W.Hero->IsPointInCombatView(Idol->GetActorLocation(),25.f));
    const FVector Start=Idol->GetActorLocation();Idol->Tick(.1f);
    TestTrue(TEXT("An offscreen ordinary Idol advances with its real walking poses"),Idol->GetActorLocation().X>Start.X&&Idol->GetCausewayVisualPose()>=2&&Idol->GetCausewayVisualPose()<=3);
    TestFalse(TEXT("An idle ordinary Idol can be displaced"),Idol->IsCausewayRooted());
    TestTrue(TEXT("An idle ordinary Idol participates in distant pursuit"),Idol->CanRelocateForPursuit());
    TestFalse(TEXT("The remote priest keeps approaching instead of casting offscreen"),Idol->HasCommittedAttack());
    // The old ranged band orbited at 280-440 units. Every sample must close.
    for(float Distance:{600.f,430.f,300.f,240.f})
    {
        W.ResetHero(Idol->GetActorLocation()+FVector(Distance,0,0));
        const FVector Before=Idol->GetActorLocation();Idol->Tick(.05f);
        TestTrue(TEXT("The priest closes through every former ranged stand-off band"),Idol->GetActorLocation().X>Before.X&&!Idol->HasCommittedAttack());
    }
    W.ResetHero(Idol->GetActorLocation()+FVector(220,0,0));Idol->Tick(.01f);
    TestTrue(TEXT("Approaching into close blast range naturally commits the real attack"),Idol->TelegraphRemaining>0.f);
    const FVector Root=Idol->GetActorLocation();
    TestTrue(TEXT("The committed priest preserves its captured footprint against displacement"),Idol->IsCausewayRooted()&&!Idol->CanRelocateForPursuit());
    TestTrue(TEXT("The blast gives its full one-second warning"),FMath::IsNearlyEqual(Idol->TelegraphRemaining,1.f,.001f));
    if(!TestEqual(TEXT("The priest has exactly one clean circular warning"),Idol->CausewayFootprints.Num(),1))return false;
    TestTrue(TEXT("The damaging circle is centered on the rooted priest with a 420-unit radius"),
        Idol->CausewayFootprints[0].A.Equals(Root)&&FMath::IsNearlyEqual(Idol->CausewayFootprints[0].Radius,420.f,.001f)&&!Idol->CausewayFootprints[0].bNonDamaging);
    const auto Captured=Idol->CausewayFootprints[0];
    W.Hero->SetActorLocation(Root+FVector(0,200,0));const float BeforeBlast=W.Hero->Health;
    Idol->Tick(.99f);
    TestEqual(TEXT("The player remains safe until the actual release"),W.Hero->Health,BeforeBlast);
    TestTrue(TEXT("Moving the player does not drag the captured circular warning"),Idol->CausewayFootprints[0].A.Equals(Captured.A)&&Idol->GetActorLocation().Equals(Root));
    Idol->Tick(.02f);const float BlastLoss=BeforeBlast-W.Hero->Health;
    TestTrue(TEXT("The actual warning releases a damaging radial blast"),BlastLoss>0.f&&Idol->CausewayActiveRemaining>0.f);
    W.ResetHero(Root+FVector(200,0,0));const float BeforeReference=W.Hero->Health;
    W.Hero->ReceiveDamage(Idol->ContactDamage*2.2f,TEXT("Test.MourningBlastReference"));
    TestTrue(TEXT("The blast deals 2.2 times contact through normal hero defenses"),FMath::IsNearlyEqual(BlastLoss,BeforeReference-W.Hero->Health,.01f));
    W.ResetHero(Root+FVector(200,0,0));const float ImpactLife=W.Hero->Health;Idol->Tick(.1f);
    TestEqual(TEXT("The release flash does not repeat damage after hit immunity resets"),W.Hero->Health,ImpactLife);
    Idol->Tick(Idol->CausewayActiveRemaining);
    TestTrue(TEXT("The priest has a brief exposed recovery after the blast"),FMath::IsNearlyEqual(Idol->CausewayRecoveryRemaining,.65f,.001f));
    W.ResetHero(Root+FVector(40,0,0));const float ContactLife=W.Hero->Health;Idol->Tick(0.f);
    TestTrue(TEXT("The priest retains its independent immediate close strike during recovery"),W.Hero->Health<ContactLife);
    W.ResetHero(Root+FVector(700,0,0));Idol->Tick(Idol->CausewayRecoveryRemaining);
    Idol->Tick(.1f);
    TestTrue(TEXT("After recovery the same priest resumes pursuit without waiting for the next attack"),Idol->GetActorLocation().X>Root.X&&!Idol->IsCausewayRooted());

    // Counterplay uses the same captured boundary, normal dodge checks and LOS.
    for(int32 Scenario=0;Scenario<5;++Scenario)
    {
        W.Reset();Idol=W.Enemy(ARogueEnemy::MourningIdolKind);
        W.ResetHero(FVector(Scenario==0?420.f:Scenario==1?421.f:200.f,0,0));
        Idol->DebugBeginCausewayAttack(0);
        if(Scenario==2){Idol->Tick(.9f);W.Hero->TryDodge();}
        if(Scenario==3)
        {
            Terrain=W.World->SpawnActor<ARogueArena>();Terrain->bSanctuary=true;Terrain->SanctuaryBlockers.Reset();
            Terrain->SanctuaryBlockers.Add({FVector2D(100,0),30.f,true});
        }
        if(Scenario==4)
        {
            W.Hero->SetActorLocation(FVector(421,0,0));
        }
        const float Life=W.Hero->Health;Idol->Tick(Idol->TelegraphRemaining);
        TestEqual(TEXT("Only an unprotected target on or inside the blast boundary is damaged"),W.Hero->Health<Life,Scenario==0);
        if(Scenario==4)
        {
            W.Hero->SetActorLocation(FVector(200,0,0));Idol->Tick(.1f);
            TestEqual(TEXT("Entering after the blast lands cannot trigger delayed damage"),W.Hero->Health,Life);
        }
        if(Scenario==3)Terrain->Destroy();
    }
    W.Reset();Idol=W.Enemy(ARogueEnemy::MourningIdolKind);
    W.ResetHero(FVector(200,0,0));Idol->DebugBeginCausewayAttack(0);
    const float PauseLife=W.Hero->Health;
    W.Mode->Phase=ERoguePhase::Paused;Idol->Tick(2.f);
    TestTrue(TEXT("Pause freezes the priest warning and prevents damage"),FMath::IsNearlyEqual(Idol->TelegraphRemaining,1.f)&&W.Hero->Health==PauseLife);
    W.Mode->Phase=ERoguePhase::Playing;Idol->CancelSpecialAttack();Idol->AttackCountdown=1000.f;Idol->Tick(2.f);
    TestTrue(TEXT("Cancel removes the priest's pending blast without a delayed hit"),Idol->CausewayFootprints.IsEmpty()&&Idol->AttackWarnings.IsEmpty()&&W.Hero->Health==PauseLife);

    for(int32 Role:{1,2})
    {
        auto* Construct=Idol->SpawnCausewayConstruct(Role,FVector(0,Role*80,0),10.f);
        if(!TestNotNull(TEXT("The real owner-linked construct factory succeeds"),Construct))return false;
        const FVector Position=Construct->GetActorLocation();Construct->Tick(.1f);
        TestTrue(TEXT("Burial Anchors and Eclipse Conductors stay planted and immune to pursuit/displacement"),
            Construct->GetActorLocation().Equals(Position,.001)&&Construct->IsCausewayRooted()&&!Construct->CanRelocateForPursuit());
    }
    return true;
}
#endif
