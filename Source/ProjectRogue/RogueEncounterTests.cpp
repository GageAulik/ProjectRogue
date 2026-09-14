#if WITH_DEV_AUTOMATION_TESTS

#include "RogueEncounterDirector.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEncounterPlanTest,"ProjectRogue.Encounters.SeededChaptersAndRecovery",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEncounterCombatTest,"ProjectRogue.Encounters.WardenPhasesWarningsAndSafety",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWardenArrivalTest,"ProjectRogue.Encounters.WardenVisibleArrivalAndBlockedRetry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueEncounterPlanTest::RunTest(const FString& Parameters)
{
    TSet<int32> Chapters;
    int32 RecoverySeconds = 0;
    TSet<int32> Formations;
    for (int32 Time=0;Time<900;++Time)
    {
        const auto Beat = RogueEncounterDirector::Evaluate(float(Time),900.f,131071);
        const auto Replay = RogueEncounterDirector::Evaluate(float(Time),900.f,131071);
        const auto ShortRun = RogueEncounterDirector::Evaluate(float(Time)*.1f,90.f,131071);
        TestEqual(TEXT("A seed recreates its authored formation"),int32(Beat.Formation),int32(Replay.Formation));
        TestEqual(TEXT("Short QA runs preserve chapter order"),Beat.Chapter,ShortRun.Chapter);
        Chapters.Add(Beat.Chapter); Formations.Add(int32(Beat.Formation));
        if (Beat.bRecovery) { ++RecoverySeconds; TestEqual(TEXT("Recovery adds at most one enemy per wave"),Beat.GroupSize,1); }
    }
    TestEqual(TEXT("A full run has six distinct chapters"),Chapters.Num(),6);
    TestTrue(TEXT("Recovery occupies a meaningful bounded portion of the run"),RecoverySeconds>=130 && RecoverySeconds<200);
    TestEqual(TEXT("The schedule uses every encounter family"),Formations.Num(),5);
    for (int32 Formation=0;Formation<5;++Formation)
        for (int32 Chapter=0;Chapter<6;++Chapter)
        {
            const auto Kinds = RogueEncounterDirector::FormationKinds(static_cast<ERogueEncounterFormation>(Formation),Chapter);
            TestEqual(TEXT("An escort has one elite while rings and flight waves use ordinary enemies"),
                Kinds.FilterByPredicate([](int32 Kind){return ARogueEnemy::IsEliteKind(Kind);}).Num(),Formation<3?1:0);
            TestTrue(TEXT("Every complete formation fits its declared bounded wave budget"),Kinds.Num()<=(Formation==int32(ERogueEncounterFormation::ShieldRing)?60:21));
        }
    TestEqual(TEXT("Full health is Warden phase one"),RogueEncounterDirector::WardenPhaseForHealth(1.f),1);
    TestEqual(TEXT("Two-thirds health starts phase two"),RogueEncounterDirector::WardenPhaseForHealth(.66f),2);
    TestEqual(TEXT("One-third health starts phase three"),RogueEncounterDirector::WardenPhaseForHealth(.33f),3);
    return true;
}

bool FRogueEncounterCombatTest::RunTest(const FString& Parameters)
{
    if (!GEngine) return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if (!TestNotNull(TEXT("Isolated encounter world"),World)) return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance=Instance; World->SetGameInstance(Instance);
    ON_SCOPE_EXIT { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    ARogueGameMode* Mode=World->SpawnActor<ARogueGameMode>();
    ARogueHero* Hero=World->SpawnActor<ARogueHero>();
    ARogueEnemy* Boss=World->SpawnActor<ARogueEnemy>();
    if (!Mode || !Hero || !Boss) return false;
    Mode->Hero=Hero; Hero->Mode=Mode; Boss->Mode=Mode; Mode->Boss=Boss;
    Mode->Phase=ERoguePhase::Playing; Mode->bInSanctuary=false;
    Mode->Enemies.Add(Boss); Boss->Initialize(5,1.f);
    Boss->SetActorLocation(FVector(0,-220,0)); Hero->SetActorLocation(FVector::ZeroVector);
    Hero->Stats.MaxHealth=1000.f; Hero->Health=1000.f;
    Boss->WardenRecoveryRemaining=Boss->AttackCountdown=0.f;
    Boss->Tick(.01f);
    TestTrue(TEXT("The first seal has a full readable windup"),Boss->TelegraphRemaining>1.2f);
    if (!TestEqual(TEXT("Phase one marks one captured ground circle"),Boss->GetWardenSeals().Num(),1)) return false;
    const FVector Captured=Boss->GetWardenSeals()[0];
    Hero->SetActorLocation(FVector(420,0,0));
    Boss->Tick(.2f);
    TestTrue(TEXT("Moving after windup does not move the damage area"),Boss->GetWardenSeals()[0].Equals(Captured));
    const float Before=Hero->Health;
    Boss->Tick(1.2f);
    TestEqual(TEXT("Leaving the warning avoids the seal"),Hero->Health,Before);
    TestTrue(TEXT("A released cast gives a melee retaliation opening"),Boss->GetWardenRecoveryRemaining()>1.8f);
    const FVector BossPosition=Boss->GetActorLocation();
    Hero->SetActorLocation(BossPosition);
    Hero->InvulnerabilityRemaining=0.f;
    Boss->Tick(.1f);
    TestEqual(TEXT("The exposed Warden does not punish melee contact"),Hero->Health,Before);

    Boss->Health=Boss->MaxHealth*.60f;
    Boss->Tick(.01f);
    TestEqual(TEXT("Damage crossing two-thirds begins phase two"),Boss->GetWardenPhase(),2);
    TestTrue(TEXT("Transition grants a recovery interval without a long passive reset"),Boss->GetWardenRecoveryRemaining()>.9f);
    const float BossBefore=Boss->Health;
    Boss->TakeHit(10.f,false);
    TestTrue(TEXT("Transitions remain vulnerable to every build"),Boss->Health<BossBefore);
    TestEqual(TEXT("Phase two opens with its signature wake rather than repeating phase one"),Boss->BossPattern,2);
    Boss->WardenRecoveryRemaining=Boss->AttackCountdown=0.f;
    // At 300 world-Y units the angled camera projects the boss below its safe
    // combat-view edge. Keep this attack fixture visible, as actual attacks require.
    Hero->SetActorLocation(BossPosition+FVector(0,200,0));
    if (!TestTrue(TEXT("Phase-two fixture keeps the Warden in combat view"),Hero->IsPointInCombatView(Boss->GetActorLocation(),25.f))) return false;
    Boss->Tick(.01f);
    TestEqual(TEXT("Phase two adds the Ferryman's Wake"),Boss->GetWardenAttackId(),2);
    TestTrue(TEXT("The wake grants extra lateral reaction time"),Boss->TelegraphRemaining>1.3f);
    TestFalse(TEXT("Standing beside the Warden avoids its wake"),ARogueEnemy::PointInCone(BossPosition,FVector(0,1,0),BossPosition+FVector(200,0,0),620.f,34.f));

    Boss->Health=Boss->MaxHealth*.3f; Boss->Tick(.01f);
    TestEqual(TEXT("Phase three cancels the older phase's pending warning"),Boss->TelegraphRemaining,0.f);
    TestEqual(TEXT("Damage crossing one-third begins phase three"),Boss->GetWardenPhase(),3);
    Boss->WardenRecoveryRemaining=Boss->AttackCountdown=0.f; Boss->Tick(.01f);
    if (!TestEqual(TEXT("Phase three captures three seals together"),Boss->GetWardenSeals().Num(),3)) return false;
    const FVector SealBefore=Boss->GetWardenSeals()[0];
    const FVector Offset(1536,0,0); Boss->ApplyWorldOffset(Offset,true);
    TestTrue(TEXT("Infinite-map rebasing preserves warning and damage agreement"),Boss->GetWardenSeals()[0].Equals(SealBefore+Offset));
    Boss->CancelSpecialAttack();
    TestEqual(TEXT("Cancel clears every ground target"),Boss->GetWardenSeals().Num(),0);
    TestEqual(TEXT("Cancel clears every owned warning actor"),Boss->AttackWarnings.Num(),0);

    Mode->Boss=nullptr; Mode->RunTime=100.f;
    ARogueEnemy* Beast=World->SpawnActor<ARogueEnemy>();
    TestTrue(TEXT("The first heavy attacker reserves its complete warning"),Mode->TryBeginEnemyAttack(Beast,1.f,true));
    TestFalse(TEXT("A second heavy attack cannot overlap the reservation"),Mode->TryBeginEnemyAttack(Boss,1.f,true));
    TestFalse(TEXT("New minor volleys also wait through the heavy warning"),Mode->TryBeginEnemyAttack(Boss,.7f,false));
    Mode->RunTime=102.f;
    TestTrue(TEXT("Attack capacity recovers after the warning and release"),Mode->TryBeginEnemyAttack(Boss,.7f,false));
    Mode->Phase=ERoguePhase::Paused;
    TestFalse(TEXT("Menus cannot acquire a new attack reservation"),Mode->TryBeginEnemyAttack(Beast,1.f,true));
    return true;
}

bool FRogueWardenArrivalTest::RunTest(const FString& Parameters)
{
    if (!GEngine) return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if (!World) return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance=Instance; World->SetGameInstance(Instance);
    ON_SCOPE_EXIT { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if (!World->SetGameMode(FURL())) return false;
    ARogueGameMode* Mode=World->GetAuthGameMode<ARogueGameMode>();
    ARogueHero* Hero=World->SpawnActor<ARogueHero>();
    ARogueArena* Arena=World->SpawnActor<ARogueArena>();
    if (!Mode || !Hero || !Arena) return false;
    World->InitializeActorsForPlay(FURL()); World->BeginPlay();
    URogueProgression* Profile=NewObject<URogueProgression>(Instance);
    Profile->Equipped.Init(FGuid(),URogueProgression::GetEquipmentSlotCount());
    Profile->TalentRanks.Init(0,URogueProgression::GetTalents().Num());
    Mode->Progression=Profile; Mode->Hero=Hero;
    // Exercise the real deadline scheduler on authored streamed terrain at both
    // sides of the logical origin and every supported zoom endpoint.
    for (const FVector Center : {FVector::ZeroVector,FVector(4200,-2700,0)})
        for (const float Width : {760.f,1030.f,1500.f})
        {
            if (Mode->Phase!=ERoguePhase::Preparation) { Mode->EndRun(false); Mode->ReturnToPreparation(); }
            Mode->StartRun(); Mode->RunSeed=131071;
            Hero->Camera->SetOrthoWidth(Width); Hero->SetActorLocation(Center);
            Arena->RefreshStreaming(Center,true);
            Mode->RunTime=Mode->RunDuration-.05f; Mode->Tick(.1f);
            if (!TestNotNull(FString::Printf(TEXT("Real scheduler finds a visible Warden arrival at zoom %.0f"),Width),Mode->Boss.Get())) return false;
            const FVector Position=Mode->Boss->GetActorLocation();
            TestTrue(TEXT("The Warden is visible before any diagnostic repositioning"),Hero->IsPointInCombatView(Position,65.f));
            TestTrue(TEXT("Arrival respects zoom-scaled separation from the hero"),
                FVector::Dist2D(Center,Position)>=Mode->GetWardenArrivalMinimumDistance()-.1f);
            TestTrue(TEXT("Arrival clears real terrain using the boss's collision radius"),
                ARogueArena::ResolveMovement(Position,Position,Mode->Boss->CollisionRadius+6.f,Mode).Equals(Position,.5f));
            TestTrue(TEXT("Visible arrival retains its full vulnerable introduction"),FMath::IsNearlyEqual(Mode->Boss->GetWardenRecoveryRemaining(),2.4f));
        }
    Mode->EndRun(false); Mode->ReturnToPreparation(); Mode->StartRun();
    // An intentionally impossible, narrower-than-supported camera fixture proves
    // that a failed search defers rather than falling back to an unseen/overlapping spawn.
    Hero->Camera->SetOrthoWidth(100.f);
    const FVector ShadePosition(180,0,0);
    ARogueEnemy* Shade=Mode->SpawnEnemy(0,&ShadePosition);
    Mode->RunTime=Mode->RunDuration-.05f; Mode->Tick(.1f);
    TestNull(TEXT("A constrained view has no offscreen fallback boss"),Mode->Boss.Get());
    TestTrue(TEXT("A deferred arrival does not erase the existing encounter"),IsValid(Shade)&&!Shade->IsActorBeingDestroyed());
    TestTrue(TEXT("Failed placement schedules a bounded retry"),Mode->NextWardenArrivalAttempt>Mode->RunTime);
    Hero->Camera->SetOrthoWidth(1030.f); Mode->RunTime+=1.1f; Mode->Tick(.1f);
    TestNotNull(TEXT("The scheduler retries successfully when visible space becomes available"),Mode->Boss.Get());
    return true;
}

#endif
