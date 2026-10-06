#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueProjectile.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueFullAuditCombat
{
struct FWorld
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;
    FWorld(FName Character=TEXT("FallenHoplite"))
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
        Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();
        auto* Arena=World->SpawnActor<ARogueArena>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
        Mode->Progression->SelectCharacter(Character);Mode->StartRun();Arena->SetSanctuary(true);
        Mode->MaximumEnemies=0;Mode->Level=20;
        for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy))Enemy->Destroy();
        Mode->Enemies.Reset();Mode->Summons->Reset();Mode->Divinity->Reset();Mode->Divinity->StartRunChoices();
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());
        Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Hero->Stats=FRogueStats();Hero->Health=Hero->Stats.MaxHealth=1000.f;Hero->SetActorLocation(FVector(150,0,0));
        Mode->bInSanctuary=false;Mode->bVictoryPending=false;Mode->bRunOverviewOpen=false;Mode->Phase=ERoguePhase::Playing;
    }
    ~FWorld()
    {
        World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    }
    bool Buy(FName Id,ERogueRarity Quality=ERogueRarity::Rare)
    {
        Mode->Phase=ERoguePhase::ChoosingBoon;
        Mode->BoonChoices={URogueDivinity::FindPower(Id)};Mode->BoonChoiceRarities={Quality};
        return Mode->Divinity->AcquireChoice(0);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditFastSummonEchoTest,
    "ProjectRogue.FullAudit.FastSummonAttacksRetainEveryEcho",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueFullAuditFastSummonEchoTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    RogueFullAuditCombat::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    const FName Parent=TEXT("AsphodelLegion");
    M->BoonRanks[D->FindPower(Parent)]=1;
    // A legal Unique build reaches a sub-0.2s interval through actual purchases;
    // no synthetic cadence investment, equipment, or Evolution is necessary.
    for(int32 Rank=2;Rank<=3;++Rank)
        if(!TestTrue(TEXT("Parent rank purchase succeeds"),W.Buy(Parent,ERogueRarity::Unique)))return false;
    for(const FName Upgrade:{FName(TEXT("PowerUpgrade.AsphodelLegion.Strength")),FName(TEXT("PowerUpgrade.AsphodelLegion.Cadence"))})
        for(int32 Rank=1;Rank<=3;++Rank)
            if(!TestTrue(TEXT("Ordinary summon upgrade purchase succeeds"),W.Buy(Upgrade,ERogueRarity::Unique)))return false;
    M->Hero->Stats=FRogueStats();M->Phase=ERoguePhase::Playing;
    const float Interval=D->GetPowerCadenceSeconds(Parent);
    AddInfo(FString::Printf(TEXT("Reachable Unique summon attack interval: %.6fs"),Interval));
    if(!TestTrue(TEXT("Ordinary upgrades can attack faster than the fixed Echo delay"),Interval<.19f))return false;
    D->Tick(.01f);M->Summons->TickComponent(.01f,LEVELTICK_All,nullptr);
    ARogueSummon* Warrior=nullptr;
    for(ARogueSummon* Ally:M->Summons->GetPool())
        if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetSourceId()==Parent){Warrior=Ally;break;}
    if(!TestNotNull(TEXT("Production formation supplies the invested warrior"),Warrior))return false;
    const FRogueSummonRequest Request=Warrior->GetBaseRequest();
    auto* Enemy=W.World->SpawnActor<ARogueEnemy>(FVector(150,70,0),FRotator::ZeroRotator);
    if(!TestNotNull(TEXT("Stationary combat target"),Enemy))return false;
    Enemy->Initialize(0,1);M->Enemies.Add(Enemy);
    // Identical public actor ticks exercise acquisition, windup, root delivery
    // and delayed Echo delivery. The only changed input is the real Echo grant.
    const auto Run=[&](bool Echo)
    {
        M->Hero->Stats.bSummonAttackEcho=Echo;
        Enemy->Health=Enemy->MaxHealth=100000.f;
        Warrior->Deactivate();Warrior->SetActorLocation(FVector(150,0,0));Warrior->Activate(Request,M,0);
        for(int32 Frame=0;Frame<300;++Frame)Warrior->Tick(1.f/120.f);
        // Stop new roots, then give every already-earned repeat its full delay.
        // This turns the audit's lower bound into an exact one-Echo-per-root check.
        Warrior->AttackRemaining=10.f;Warrior->WindupRemaining=0.f;
        Warrior->Tick(.3f);
        TestTrue(TEXT("Every summon Echo drains after the final root"),Warrior->AttackEchoes.IsEmpty());
        return Enemy->MaxHealth-Enemy->Health;
    };
    const float RootDamage=Run(false),WithEcho=Run(true);
    AddInfo(FString::Printf(TEXT("Root-only damage %.3f; identical fast attacks with Echo %.3f"),RootDamage,WithEcho));
    TestTrue(TEXT("Stationary ordinary attacks connect"),RootDamage>0.f);
    TestTrue(TEXT("Every fast summon attack retains exactly one half-damage Echo"),FMath::IsNearlyEqual(WithEcho,RootDamage*1.5f,.2f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditFastRangedEchoTest,
    "ProjectRogue.FullAudit.FastRangedAttacksRetainEveryEcho",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueFullAuditFastRangedEchoTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    RogueFullAuditCombat::FWorld W(TEXT("Atalanta"));auto* M=W.Mode;auto* Hero=M->Hero.Get();
    for(const FName Upgrade:{FName(TEXT("Bow.DrawStrength")),FName(TEXT("Bow.Fletching")),FName(TEXT("Bow.Broadheads"))})
        for(int32 Rank=1;Rank<=3;++Rank)
            if(!TestTrue(TEXT("Ordinary bow purchase succeeds"),W.Buy(Upgrade)))return false;
    Hero->RefreshStats();M->Phase=ERoguePhase::Playing;
    const float Interval=Hero->GetCombatStats().AttackInterval;
    AddInfo(FString::Printf(TEXT("Reachable Rare bow attack interval: %.6fs"),Interval));
    if(!TestTrue(TEXT("Purchased bow upgrades produce a finite positive attack interval"),FMath::IsFinite(Interval)&&Interval>0.f))return false;
    // This regression exercises overlapping Echo deadlines, not the balance
    // strength of nine purchases. The slower weapon baseline no longer reaches
    // the old sub-Echo interval on those purchases alone, so explicitly stage
    // a 150ms attack cycle while retaining the real weapon and Echo machinery.
    Hero->Stats.AttackInterval*=.15f/Interval;
    if(!TestTrue(TEXT("The controlled fast-attack fixture reaches the intended 150ms cycle"),
        FMath::IsNearlyEqual(Hero->GetCombatStats().AttackInterval,.15f,.00001f)))return false;
    Hero->Stats.bBasicAttackEcho=true;
    Hero->SetManualAim(true,Hero->GetActorLocation()+FVector(1000,0,0));
    // Tick only the hero, retaining released arrows for an exact emission count.
    // At this duration the count remains far below the projectile budget.
    for(int32 Frame=0;Frame<300;++Frame)Hero->Tick(1.f/120.f);
    int32 Roots=0,Echoes=0;
    for(TActorIterator<ARogueProjectile> It(W.World);It;++It)
        if(!It->IsActorBeingDestroyed())
        {
            if(It->IsPrimaryProjectile())++Roots;
            else ++Echoes;
        }
    AddInfo(FString::Printf(TEXT("Fast bow releases: %d root arrows and %d delayed Echo arrows"),Roots,Echoes));
    TestTrue(TEXT("Public automatic combat releases repeated bow attacks"),Roots>=8);
    // Only the last 0.2s of roots may still be waiting on their delayed copy.
    TestTrue(TEXT("Fast bow attacks do not overwrite earlier pending Echo arrows"),Echoes>=Roots-3);
    Hero->AttackCountdown=10.f;Hero->bAttackPending=false;Hero->Tick(.3f);
    int32 DrainedEchoes=0;
    for(TActorIterator<ARogueProjectile> It(W.World);It;++It)
        if(!It->IsActorBeingDestroyed()&&!It->IsPrimaryProjectile())++DrainedEchoes;
    TestEqual(TEXT("Every released bow root has exactly one Echo after the final delay"),DrainedEchoes,Roots);
    TestTrue(TEXT("Completed ranged Echoes cannot schedule another generation"),Hero->PendingWeaponEchoes.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditEchoLifecycleTest,
    "ProjectRogue.FullAudit.CapturedEchoQueuesRespectTimingAndLifecycle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueFullAuditEchoLifecycleTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    RogueFullAuditCombat::FWorld W;auto* M=W.Mode;auto* Hero=M->Hero.Get();
    const auto ClearShots=[&]()
    {
        for(TActorIterator<ARogueProjectile> It(W.World);It;++It)It->Destroy();
    };
    const auto CountShots=[&](bool Primary)
    {
        int32 Count=0;
        for(TActorIterator<ARogueProjectile> It(W.World);It;++It)
            if(!It->IsActorBeingDestroyed()&&It->IsPrimaryProjectile()==Primary)++Count;
        return Count;
    };
    for(const FName Character:{FName(TEXT("Atalanta")),FName(TEXT("Hecate")),FName(TEXT("FallenHoplite"))})
    {
        ClearShots();M->Phase=ERoguePhase::Preparation;M->Progression->SelectCharacter(Character);
        Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Stats.Damage=100.f;Hero->Stats.CritChance=-1.f;
        Hero->Stats.bBasicAttackEcho=true;Hero->Stats.ProjectileCount=4;Hero->Stats.MeleeEchoCount=3;
        Hero->SignatureAbility=NAME_None;Hero->AttackCountdown=10.f;
        M->Phase=ERoguePhase::Playing;M->bVictoryPending=false;
        Hero->SetManualAim(true,Hero->GetActorLocation()+FVector(1000,0,0));
        Hero->VolleyCount=2;const float FirstDamage=Hero->GetCombatStats().Damage*.5f;Hero->FireWeapon();
        Hero->Tick(.05f);
        Hero->Stats.Damage=200.f;
        Hero->SetManualAim(true,Hero->GetActorLocation()+FVector(0,1000,0));
        Hero->VolleyCount=5;const float SecondDamage=Hero->GetCombatStats().Damage*.5f;Hero->FireWeapon();
        TestEqual(TEXT("Bow, staff and thrown spear each retain both overlapping roots"),Hero->PendingWeaponEchoes.Num(),2);
        if(Hero->PendingWeaponEchoes.Num()!=2)return false;
        TestTrue(TEXT("Multiple Echo enablers keep one captured damage and aim per root"),
            FMath::IsNearlyEqual(Hero->PendingWeaponEchoes[0].Damage,FirstDamage,.001f)&&
            FMath::IsNearlyEqual(Hero->PendingWeaponEchoes[1].Damage,SecondDamage,.001f)&&
            Hero->PendingWeaponEchoes[0].Direction.Equals(FVector::ForwardVector)&&
            Hero->PendingWeaponEchoes[1].Direction.Equals(FVector::RightVector));
        for(const auto& Echo:Hero->PendingWeaponEchoes)
            TestTrue(TEXT("Captured weapon Echoes carry damage without status, chains, splits or proc permission"),
                Echo.Options.bIsEcho&&!Echo.Options.bPrimary&&!Echo.Options.bAllowProcs&&Echo.Options.bSecondaryWeaponHit&&
                !Echo.Options.WeaponVolley.IsValid()&&Echo.Options.ChainCount==0&&Echo.Options.SplitCount==0&&
                Echo.Options.BleedDamagePerSecond==0.f&&Echo.Options.SlowDuration==0.f&&
                Echo.Options.StatusPayload.Effect==ERogueStatusEffect::None);
        const float BeforePause=Hero->PendingWeaponEchoes[0].Remaining;
        M->Phase=ERoguePhase::Paused;Hero->Tick(5.f);
        TestEqual(TEXT("Menus freeze every pending weapon Echo"),Hero->PendingWeaponEchoes[0].Remaining,BeforePause);
        Hero->Stats.Damage=999.f;Hero->Stats.bBasicAttackEcho=false;Hero->Stats.ProjectileCount=1;Hero->Stats.MeleeEchoCount=0;
        M->Phase=ERoguePhase::Playing;Hero->Tick(.14f);
        TestEqual(TEXT("No ranged Echo releases before its own delay"),CountShots(false),0);
        Hero->Tick(.02f);
        TestEqual(TEXT("The first ranged Echo releases without waiting on the second root"),CountShots(false),1);
        TestEqual(TEXT("The later ranged root keeps its independent remaining delay"),Hero->PendingWeaponEchoes.Num(),1);
        Hero->Tick(.05f);
        TestEqual(TEXT("Every ranged root emits one repeat despite later stat changes"),CountShots(false),2);
        TestEqual(TEXT("Echo delivery does not add primary projectiles"),CountShots(true),2);
        TestTrue(TEXT("Weapon queue drains completely without recursive copies"),Hero->PendingWeaponEchoes.IsEmpty());

        Hero->Stats.bBasicAttackEcho=true;Hero->VolleyCount=2;Hero->FireWeapon();
        Hero->ResetForRun();TestTrue(TEXT("Run reset clears pending weapon Echoes"),Hero->PendingWeaponEchoes.IsEmpty());
        Hero->Stats.bBasicAttackEcho=true;Hero->VolleyCount=2;Hero->FireWeapon();
        M->Phase=ERoguePhase::Preparation;Hero->Tick(.01f);
        TestTrue(TEXT("Returning to preparation clears pending weapon Echoes"),Hero->PendingWeaponEchoes.IsEmpty());
        M->Phase=ERoguePhase::Playing;Hero->VolleyCount=2;Hero->FireWeapon();
        Hero->ReceiveDamage(100000.f,TEXT("Test.EchoQueue.Fatal"));
        TestTrue(TEXT("A fatal hit immediately clears pending weapon Echoes"),Hero->PendingWeaponEchoes.IsEmpty());
    }

    ClearShots();Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Stats.bSummonAttackEcho=true;
    M->Phase=ERoguePhase::Playing;M->bVictoryPending=false;
    const FVector Origin(150,0,0);
    Hero->SetActorLocation(Origin);
    auto* Enemy=W.World->SpawnActor<ARogueEnemy>(Origin+FVector(70,0,0),FRotator::ZeroRotator);
    Enemy->Initialize(0,1);Enemy->Health=Enemy->MaxHealth=10000.f;M->Enemies.Add(Enemy);
    auto* Ally=W.World->SpawnActor<ARogueSummon>(Origin,FRotator::ZeroRotator);
    FRogueSummonRequest Request;Request.SourceId=TEXT("AsphodelLegion");Request.Kind=ERogueSummonKind::SkeletonWarrior;
    Request.Damage=100.f;Request.MaxHealth=100.f;Request.Duration=100.f;Request.AttackRange=130.f;Request.AttackInterval=10.f;Request.MoveSpeed=0.f;
    Ally->Activate(Request,M,0);Ally->Target=Enemy;Ally->AttackAim=FVector::ForwardVector;Ally->AttackRemaining=10.f;
    Ally->ReleaseAttack();Ally->Tick(.05f);
    Request.Damage=200.f;Ally->RefreshStats(Request);Ally->ReleaseAttack();
    TestEqual(TEXT("Ordinary summon roots keep independent pending repeats"),Ally->AttackEchoes.Num(),2);
    if(Ally->AttackEchoes.Num()!=2)return false;
    const float AfterRoots=Enemy->Health,BeforePause=Ally->AttackEchoes[0].Remaining;
    M->Phase=ERoguePhase::ChoosingBoon;Ally->Tick(5.f);
    TestEqual(TEXT("Choice menus freeze the summon Echo queue"),Ally->AttackEchoes[0].Remaining,BeforePause);
    const FVector Offset(0,100,0);
    Ally->ApplyWorldOffset(Offset,true);Enemy->SetActorLocation(Enemy->GetActorLocation()+Offset);
    TestTrue(TEXT("World rebasing moves every pending summon origin"),
        Ally->AttackEchoes[0].Origin.Equals(Origin+Offset)&&Ally->AttackEchoes[1].Origin.Equals(Origin+Offset));
    Request.Damage=999.f;Request.AttackRange=1.f;Request.bMagical=true;Ally->RefreshStats(Request);
    Hero->Stats.bSummonAttackEcho=false;
    M->Phase=ERoguePhase::Playing;Ally->Tick(.14f);
    TestEqual(TEXT("Summon repeats retain the fixed delay"),Enemy->Health,AfterRoots);
    Ally->Tick(.02f);
    TestTrue(TEXT("The first summon Echo uses its captured damage and reach after a stat refresh"),FMath::IsNearlyEqual(Enemy->Health,AfterRoots-50.f,.01f));
    Ally->Tick(.05f);
    TestTrue(TEXT("The second summon Echo keeps its own captured damage"),FMath::IsNearlyEqual(Enemy->Health,AfterRoots-150.f,.01f));
    TestTrue(TEXT("Summon repeats never queue another Echo"),Ally->AttackEchoes.IsEmpty());

    Hero->Stats.bSummonAttackEcho=true;Request.Damage=100.f;Request.AttackRange=130.f;Request.bMagical=false;
    Ally->RefreshStats(Request);Ally->ReleaseAttack();
    TestEqual(TEXT("Lifecycle probe starts with a genuinely pending attack"),Ally->AttackEchoes.Num(),1);
    Ally->Deactivate();TestTrue(TEXT("Pooling clears every pending summon Echo"),Ally->AttackEchoes.IsEmpty());
    Ally->Activate(Request,M,0);Ally->Target=Enemy;Ally->AttackAim=FVector::ForwardVector;
    TestTrue(TEXT("Reactivation cannot inherit another summon lifetime's Echo"),Ally->AttackEchoes.IsEmpty());
    Ally->ReleaseAttack();Ally->ReceiveDamage(100000.f);
    TestTrue(TEXT("Summon death immediately cancels its earned but unreleased Echoes"),Ally->AttackEchoes.IsEmpty());

    // The same ordinary-summon queue must retain ranged repeats too. Losing one
    // archer target must not prevent a later, still-valid root from repeating.
    ClearShots();Ally->Deactivate();Request.SourceId=TEXT("OssuaryArchers");Request.Kind=ERogueSummonKind::SkeletonArcher;Request.AttackRange=300.f;
    Ally->Activate(Request,M,0);Ally->Target=Enemy;Ally->AttackRemaining=10.f;
    Ally->ReleaseAttack();Ally->Tick(.05f);
    auto* Other=W.World->SpawnActor<ARogueEnemy>(Ally->GetActorLocation()+FVector(80,0,0),FRotator::ZeroRotator);
    Other->Initialize(0,1);M->Enemies.Add(Other);Ally->Target=Other;Ally->ReleaseAttack();
    TestEqual(TEXT("Archer roots also accumulate instead of replacing an earlier repeat"),Ally->AttackEchoes.Num(),2);
    Enemy->Destroy();Ally->Tick(.16f);
    TestEqual(TEXT("An invalid earlier archer target consumes only its own repeat"),CountShots(false),2);
    Ally->Tick(.06f);
    TestEqual(TEXT("A later valid archer Echo still releases after the invalid target"),CountShots(false),3);
    TestTrue(TEXT("Archer queue drains without recursive copies"),Ally->AttackEchoes.IsEmpty());
    Ally->Deactivate();return true;
}
#endif
