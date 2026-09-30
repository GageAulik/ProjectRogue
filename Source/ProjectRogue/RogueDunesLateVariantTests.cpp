#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemy.h"
#include "RogueDunesBolt.h"
#include "RogueDunesAnimation.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWarningSigil.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesLateVariantTest,
    "ProjectRogue.AshenDunes.LateVariantsIdentityArtAndCombat",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueDunesLateVariantTest::RunTest(const FString& Parameters)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Late-variant isolated world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    for(TActorIterator<ARogueArena> Arena(World);Arena;++Arena)Arena->Destroy();
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);
    Mode->Phase=ERoguePhase::Playing;Mode->bInSanctuary=false;Mode->bVictoryPending=false;
    Mode->bArtPreview=true;Mode->Divinity=nullptr;Mode->Expedition=nullptr;
    Hero->Stats.MaxHealth=Hero->Health=100000.f;Hero->SetActorLocation(FVector(230,0,0));
    const auto Spawn=[&](int32 Kind)
    {auto* E=World->SpawnActor<ARogueEnemy>();E->Initialize(Kind,1.f);Mode->Enemies.Add(E);return E;};

    for(int32 Kind:{ARogueEnemy::DuneHopliteKind,ARogueEnemy::EmberLamiaKind})
    {
        auto* E=Spawn(Kind);const bool Vanguard=Kind==ARogueEnemy::DuneHopliteKind;
        const auto Variant=Vanguard?ERogueDunesLateVariant::ArmoredVanguard:ERogueDunesLateVariant::VeteranSpellcaster;
        const float HP=E->MaxHealth,Damage=E->ContactDamage,Speed=E->MoveSpeed,Radius=E->CollisionRadius;
        const FName Source=E->DamageSource(TEXT("Melee"));
        const auto BaseSheet=E->DunesArtName;
        TestTrue(TEXT("Matching ordinary actor accepts its run-local variant"),E->ConfigureDunesLateVariant(Variant));
        TestEqual(TEXT("Variant retains the stable ordinary kind"),E->Kind,Kind);
        TestFalse(TEXT("Variant is not an elite or boss"),ARogueEnemy::IsEliteKind(E->Kind)||ARogueEnemy::IsMajorBossKind(E->Kind));
        TestFalse(TEXT("Vanguard does not acquire large-shield player blocking"),E->BlocksPlayerMovement());
        TestTrue(TEXT("Variant has the requested modest durability and damage increase"),
            FMath::IsNearlyEqual(E->MaxHealth,HP*(Vanguard?2.f:1.8f),.01f)&&
            FMath::IsNearlyEqual(E->ContactDamage,Damage*(Vanguard?1.12f:1.1f),.01f));
        TestTrue(TEXT("Variant preserves walking speed, collision and report identity"),
            E->MoveSpeed==Speed&&E->CollisionRadius==Radius&&E->DamageSource(TEXT("Melee"))==Source);
        TestTrue(TEXT("Variant changes to distinct authored armor or staff artwork"),E->DunesArtName!=BaseSheet&&E->bDunesHasArt&&
            E->DunesArtName==FName(Vanguard?TEXT("SpearCommander"):TEXT("OracleLamia")));
        auto* Material=Cast<UMaterialInstanceDynamic>(E->DunesArt->GetMaterial(0));
        if(!TestNotNull(TEXT("Variant has a sampled authored material"),Material))return false;
        const float GridX=Material->K2_GetScalarParameterValue(TEXT("GridX")),GridY=Material->K2_GetScalarParameterValue(TEXT("GridY"));
        TestTrue(TEXT("Reused champion art remains at the ordinary 48-pixel budget"),FMath::Max(GridX,GridY)==48.f&&FMath::Min(GridX,GridY)>0.f);
        const float AdjustedHP=E->MaxHealth;
        TestFalse(TEXT("Repeated configuration cannot stack bonuses"),E->ConfigureDunesLateVariant(Variant));
        TestEqual(TEXT("Duplicate configuration leaves health unchanged"),E->MaxHealth,AdjustedHP);
        E->Initialize(Kind,1.f);
        TestTrue(TEXT("Reinitializing resets the variant, stats and ordinary artwork"),
            E->GetDunesLateVariant()==ERogueDunesLateVariant::None&&E->MaxHealth==HP&&E->ContactDamage==Damage&&E->DunesArtName==BaseSheet);
        E->Destroy();
    }
    auto* Unrelated=Spawn(ARogueEnemy::BronzeSentinelKind);const float OrdinaryHP=Unrelated->MaxHealth;
    TestFalse(TEXT("Unrelated kinds reject the variant"),Unrelated->ConfigureDunesLateVariant(ERogueDunesLateVariant::ArmoredVanguard));
    TestEqual(TEXT("Rejected configuration never changes ordinary health"),Unrelated->MaxHealth,OrdinaryHP);Unrelated->Destroy();

    auto* Vanguard=Spawn(ARogueEnemy::DuneHopliteKind);
    Vanguard->ConfigureDunesLateVariant(ERogueDunesLateVariant::ArmoredVanguard);Vanguard->BeginDunesWarning();
    TestTrue(TEXT("Vanguard captures a short, clean warned lunge"),Vanguard->bDunesCharge&&Vanguard->DunesFootprints.Num()==1&&
        Vanguard->DunesFootprints[0].Shape==1&&FMath::IsNearlyEqual(Vanguard->TelegraphRemaining,.85f)&&
        FMath::IsNearlyEqual(FVector::Dist2D(Vanguard->DunesOrigin,Vanguard->DunesEnd),240.f,.01f));
    const FVector CapturedAim=Vanguard->DunesAim,End=Vanguard->DunesEnd;
    const float Clock=Vanguard->TelegraphRemaining;Hero->SetActorLocation(FVector(25,0,0));FVector Movement;
    TestTrue(TEXT("Contact melee remains immediate during the variant's lunge warning"),Vanguard->TickCloseMelee(0.f,Movement));
    TestTrue(TEXT("Contact does not restart or replace the special warning"),Vanguard->TelegraphRemaining==Clock&&Vanguard->GetCloseMeleeVisualPhase()==0&&Vanguard->CloseMeleeCooldownRemaining==1.4f);
    Mode->Phase=ERoguePhase::Paused;Vanguard->Tick(2.f);
    TestEqual(TEXT("Pause preserves the variant warning clock"),Vanguard->TelegraphRemaining,Clock);Mode->Phase=ERoguePhase::Playing;
    const FVector Offset(25000,-12000,0);Vanguard->ApplyWorldOffset(Offset,true);
    TestTrue(TEXT("Rebase preserves the captured lunge"),Vanguard->DunesEnd.Equals(End+Offset)&&Vanguard->DunesAim.Equals(CapturedAim));
    Vanguard->ApplyWorldOffset(-Offset,true);Hero->SetActorLocation(FVector(0,600,0));
    Vanguard->Tick(1.f);
    TestTrue(TEXT("Lunge waits for full warning and uses its authored thrust pose"),Vanguard->DunesActiveRemaining>0.f&&Vanguard->GetDunesVisualPose()==12&&Vanguard->GetActorLocation().IsNearlyZero());
    Vanguard->Tick(.6f);
    TestTrue(TEXT("Lunge travels only to its captured endpoint and enters recovery"),Vanguard->GetActorLocation().Equals(End,.01f)&&Vanguard->DunesRecoveryRemaining>0.f);
    TestTrue(TEXT("Variant recovery slows repeated special attacks"),Vanguard->AttackCountdown>=3.f);Vanguard->Destroy();

    // Terrain must shorten the captured warning and the actual advance equally.
    auto* Terrain=World->SpawnActor<ARogueArena>();Terrain->SetSanctuary(true);
    auto* Blocked=Spawn(ARogueEnemy::DuneHopliteKind);Blocked->SetActorLocation(FVector(450,0,0));Hero->SetActorLocation(FVector(850,0,0));
    Blocked->ConfigureDunesLateVariant(ERogueDunesLateVariant::ArmoredVanguard);Blocked->BeginDunesWarning();
    const FVector Clipped=Blocked->DunesEnd;
    TestTrue(TEXT("Solid sanctuary edge clips the vanguard route"),FVector::Dist2D(Blocked->DunesOrigin,Clipped)<240.f);
    Blocked->Tick(1.f);Blocked->Tick(.6f);
    TestTrue(TEXT("Vanguard cannot lunge through its terrain-clipped endpoint"),Blocked->GetActorLocation().Equals(Clipped,.01f));
    Blocked->Destroy();Terrain->Destroy();

    Hero->SetActorLocation(FVector(400,0,0));auto* Veteran=Spawn(ARogueEnemy::EmberLamiaKind);
    Veteran->ConfigureDunesLateVariant(ERogueDunesLateVariant::VeteranSpellcaster);Veteran->BeginDunesWarning();
    TestTrue(TEXT("Veteran warns a single deliberate five-bolt fan for a full second"),
        Veteran->DunesStepCount==1&&Veteran->DunesShotDirections.Num()==5&&Veteran->TelegraphRemaining==1.f);
    const auto FirstDirections=Veteran->DunesShotDirections;
    TestTrue(TEXT("Every shot has its own captured path segments"),Veteran->DunesFootprints.Num()==5*ARogueDunesBolt::Segments&&Veteran->AttackWarnings.Num()==Veteran->DunesFootprints.Num());
    Veteran->CancelSpecialAttack();Veteran->DunesPattern=1;Veteran->BeginDunesWarning();
    TestFalse(TEXT("The next deliberate spread shifts its safe gaps"),Veteran->DunesShotDirections[0].Equals(FirstDirections[0],.01f));
    Hero->SetActorLocation(FVector(2000,2000,0));Veteran->Tick(1.01f);
    TArray<TWeakObjectPtr<AActor>> Shots=Veteran->DunesProjectiles;
    TestEqual(TEXT("Veteran releases exactly the warned five bolts"),Shots.Num(),5);
    Veteran->Die(true);
    for(auto& Shot:Shots)if(auto* Actor=Shot.Get())
    {
        const FVector Before=Actor->GetActorLocation();Actor->Tick(.1f);
        TestTrue(TEXT("Released veteran bolts keep moving after their caster dies"),!Actor->IsActorBeingDestroyed()&&!Actor->GetActorLocation().Equals(Before,.01f));
    }
    return true;
}
#endif
