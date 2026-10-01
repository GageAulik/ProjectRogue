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
    "ProjectRogue.Causeway.SupportCoordinationArmorAndRootedIdol",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayRolesTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    FCausewayRolesWorld W;

    auto* Idol=W.Enemy(ARogueEnemy::MourningIdolKind);
    auto* Ally=W.Enemy(ARogueEnemy::OathboundHopliteKind,FVector(100,0,0));
    TestEqual(TEXT("An idle Idol grants no outgoing damage bonus"),Ally->GetCausewaySupportMultiplier(),1.f);
    Idol->CausewayActiveRemaining=3.f;
    TestEqual(TEXT("A living active Idol grants twenty percent outgoing damage"),Ally->GetCausewaySupportMultiplier(),1.2f);
    TestEqual(TEXT("An Idol cannot receive its own support bonus"),Idol->GetCausewaySupportMultiplier(),1.f);
    Ally->SetActorLocation(FVector(360,0,0));
    TestEqual(TEXT("Support includes the authored radius boundary"),Ally->GetCausewaySupportMultiplier(),1.2f);
    Ally->SetActorLocation(FVector(361,0,0));
    TestEqual(TEXT("Leaving the circle removes support immediately"),Ally->GetCausewaySupportMultiplier(),1.f);
    Ally->SetActorLocation(FVector(100,0,0));
    auto* SecondIdol=W.Enemy(ARogueEnemy::MourningIdolKind,FVector(0,80,0));SecondIdol->CausewayActiveRemaining=3.f;
    TestEqual(TEXT("Overlapping Idol circles never stack"),Ally->GetCausewaySupportMultiplier(),1.2f);

    // Drive the real independent contact channel and clear hero immunity
    // between samples so health loss proves the outgoing integration.
    Ally->ContactDamage=100.f;Ally->MoveSpeed=0.f;Ally->AttackCountdown=1000.f;
    const auto ContactLoss=[&]()
    {
        W.ResetHero(Ally->GetActorLocation()+FVector(40,0,0));
        Ally->CloseMeleeCooldownRemaining=0.f;
        const float Before=W.Hero->Health;Ally->Tick(0.f);return Before-W.Hero->Health;
    };
    const float SupportedContact=ContactLoss();
    TestTrue(TEXT("Supported contact actually deals damage"),SupportedContact>0.f);
    Idol->TakeHit(1000000.f,false);
    TestTrue(TEXT("The first support source was actually killed"),Idol->bDead);
    TestEqual(TEXT("One surviving Idol keeps the same nonstacking bonus"),Ally->GetCausewaySupportMultiplier(),1.2f);
    SecondIdol->TakeHit(1000000.f,false);
    TestTrue(TEXT("The final support source was actually killed"),SecondIdol->bDead);
    TestEqual(TEXT("Killing the final source removes support immediately"),Ally->GetCausewaySupportMultiplier(),1.f);
    const float OrdinaryContact=ContactLoss();
    TestTrue(TEXT("The live support bonus changes actual contact damage by twenty percent"),
        OrdinaryContact>0.f&&FMath::IsNearlyEqual(SupportedContact,OrdinaryContact*1.2f,.01f));

    W.Reset();
    Idol=W.Enemy(ARogueEnemy::MourningIdolKind);Idol->CausewayActiveRemaining=3.f;
    Ally=W.Enemy(ARogueEnemy::OathboundHopliteKind,FVector(200,0,0));
    auto* Terrain=W.World->SpawnActor<ARogueArena>();Terrain->bSanctuary=true;Terrain->SanctuaryBlockers.Reset();
    Terrain->SanctuaryBlockers.Add({FVector2D(100,0),30.f,true});
    TestFalse(TEXT("The support fixture has a real solid obstruction"),
        ARogueHero::HasClearMeleePath(Idol,Idol->GetActorLocation(),Ally->GetActorLocation(),3.f));
    TestEqual(TEXT("Terrain blocks the Idol's support inside its radius"),Ally->GetCausewaySupportMultiplier(),1.f);
    Terrain->Destroy();
    TestEqual(TEXT("Clearing the obstruction immediately restores live support"),Ally->GetCausewaySupportMultiplier(),1.2f);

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
    Idol=W.Enemy(ARogueEnemy::MourningIdolKind);Idol->AttackCountdown=1000.f;
    W.ResetHero(FVector(400,0,0));const FVector Root=Idol->GetActorLocation();Idol->Tick(.1f);
    TestTrue(TEXT("An idle Idol stays rooted even when ordinary ranged movement would strafe"),Idol->GetActorLocation().Equals(Root,.001f));
    W.ResetHero(FVector(180,0,0));
    Ally=W.Enemy(ARogueEnemy::OathboundHopliteKind,FVector(0,150,0));
    if(!TestTrue(TEXT("The rooted Idol starts its support warning"),Idol->DebugBeginCausewayAttack(0)))return false;
    TestTrue(TEXT("The support circle gives the full 1.2-second warning"),FMath::IsNearlyEqual(Idol->TelegraphRemaining,1.2f,.001f));
    TestEqual(TEXT("The support warning grants no early bonus"),Ally->GetCausewaySupportMultiplier(),1.f);
    if(!TestEqual(TEXT("The Idol has one support circle"),Idol->CausewayFootprints.Num(),1))return false;
    TestTrue(TEXT("The circle is centered on the rooted Idol with a 360-unit radius"),
        Idol->CausewayFootprints[0].A.Equals(Root)&&FMath::IsNearlyEqual(Idol->CausewayFootprints[0].Radius,360.f,.001f));
    const float AuraLife=W.Hero->Health;Idol->Tick(Idol->TelegraphRemaining);
    TestTrue(TEXT("The real warning releases a three-second support interval"),FMath::IsNearlyEqual(Idol->CausewayActiveRemaining,3.f,.001f));
    TestEqual(TEXT("Releasing the circle never damages a hero inside it"),W.Hero->Health,AuraLife);
    TestEqual(TEXT("Only the released interval grants support"),Ally->GetCausewaySupportMultiplier(),1.2f);
    Idol->Tick(2.9f);
    TestEqual(TEXT("Standing inside the active support circle remains harmless"),W.Hero->Health,AuraLife);
    TestTrue(TEXT("The Idol stays rooted through its complete support cast"),Idol->GetActorLocation().Equals(Root,.001f));
    TestEqual(TEXT("Support persists until the end of its authored interval"),Ally->GetCausewaySupportMultiplier(),1.2f);
    Idol->Tick(.11f);
    TestEqual(TEXT("The support bonus expires with the active interval"),Ally->GetCausewaySupportMultiplier(),1.f);
    W.ResetHero(FVector(40,0,0));const float ContactLife=W.Hero->Health;Idol->Tick(0.f);
    TestTrue(TEXT("The rooted support role still deals its ordinary immediate close strike"),W.Hero->Health<ContactLife);
    return true;
}
#endif
