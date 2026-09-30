#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProjectile.h"
#include "RogueProgression.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueBossProjectilePierceTest,"ProjectRogue.Combat.WardenProjectilesPierceAlliesOnce",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueBossProjectilePierceTest::RunTest(const FString& Parameters)
{
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Isolated projectile world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Mode=World->SpawnActor<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    if(!Mode||!Hero)return false;
    Mode->Hero=Hero;Hero->Mode=Mode;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
    Mode->Phase=ERoguePhase::Playing;Mode->bInSanctuary=false;Hero->Stats=FRogueStats();Hero->Health=100.f;
    Hero->SetActorLocation(FVector(350,0,0));
    FRogueSummonRequest Request;Request.Kind=ERogueSummonKind::Ghost;Request.SourceId=TEXT("ShadesOfStyx");Request.MaxHealth=100.f;
    if(!TestEqual(TEXT("Three real allies enter the director pool"),Mode->Summons->SummonBurst(Request,3),3))return false;
    const auto& Allies=Mode->Summons->GetPool();
    Allies[0]->SetActorLocation(FVector(100,0,0));Allies[1]->SetActorLocation(FVector(200,0,0));Allies[2]->SetActorLocation(FVector(450,0,0));
    for(ARogueSummon* Ally:Allies)Ally->Health=Ally->MaxHealth=100.f;
    const auto Shot=[&](FName Source)
    {
        auto* Projectile=World->SpawnActor<ARogueProjectile>();Projectile->Mode=Mode;
        Projectile->Initialize(FVector::ForwardVector,10.f,0,true,1000.f);Projectile->SetDamageSource(Source);return Projectile;
    };
    auto* Warden=Shot(TEXT("Enemy.Warden.SoulTithe"));Warden->Tick(.2f);
    TestEqual(TEXT("A Warden bolt damages the first ally"),Allies[0]->Health,90.f);
    TestEqual(TEXT("The same swept segment also damages the second ally"),Allies[1]->Health,90.f);
    TestFalse(TEXT("Allies do not consume Warden soul bolts"),Warden->IsActorBeingDestroyed());
    Warden->Tick(.01f);
    TestEqual(TEXT("Remaining inside one ally cannot damage it again next frame"),Allies[1]->Health,90.f);
    Warden->Tick(.3f);
    TestTrue(TEXT("Player impact still consumes the Warden bolt"),Warden->IsActorBeingDestroyed());
    TestEqual(TEXT("The player behind the army receives the real hit"),Hero->Health,90.f);
    TestEqual(TEXT("An ally behind that player impact is untouched"),Allies[2]->Health,100.f);
    for(ARogueSummon* Ally:Allies)Ally->Health=100.f;
    Hero->Health=100.f;Hero->InvulnerabilityRemaining=0.f;
    auto* Archer=Shot(TEXT("Enemy.Archer.Projectile"));Archer->Tick(.6f);
    TestTrue(TEXT("An ordinary enemy bolt still stops on the first ally"),Archer->IsActorBeingDestroyed());
    TestEqual(TEXT("Ordinary bolt damages only its first ally"),Allies[0]->Health,90.f);
    TestEqual(TEXT("The second ally keeps ordinary projectile protection"),Allies[1]->Health,100.f);
    TestEqual(TEXT("The player keeps ordinary projectile protection"),Hero->Health,100.f);
    return true;
}
#endif
