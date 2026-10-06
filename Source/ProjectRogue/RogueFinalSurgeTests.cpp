#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEncounterDirector.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueExpedition.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "RogueObolLedger.h"
#include "RoguePickup.h"
#include "RogueProjectile.h"
#include "RogueArena.h"
#include "RogueWardenPatterns.h"
#include "RogueCombatTextSubsystem.h"
#include "RogueRunReport.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueFinalSurgeTests
{
struct FFixture
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();if(!Mode||!Hero)return false;
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Hero->SetActorLocation(FVector::ZeroVector);Hero->Camera->SetOrthoWidth(1500.f);
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        return true;
    }
    void Clear(){const auto Enemies=Mode->Enemies;for(ARogueEnemy* E:Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();}
    bool Fill(int32 Count)
    {
        const FVector Position(800,0,0);
        while(Mode->Enemies.Num()<Count)if(!Mode->SpawnEnemy(0,&Position))return false;
        return true;
    }
    ~FFixture(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFinalSurgeTest,"ProjectRogue.Encounters.FinalSurgeBoundariesCapsPrioritiesAndArrival",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFinalSurgeTest::RunTest(const FString&)
{
    for(float Time:{839.f,840.f,880.f,899.f})
    {
        const auto Beat=RogueEncounterDirector::Evaluate(Time,900.f,131071);
        TestEqual(TEXT("Final surge starts precisely at fourteen minutes"),Beat.bFinalSurge,Time>=840.f);
        if(Time>=840.f)
        {
            TestFalse(TEXT("Final surge has no recovery"),Beat.bRecovery);
            TestEqual(TEXT("Final surge requests eight enemies"),Beat.GroupSize,8);
            TestEqual(TEXT("Denser final surge requests waves every tenth of a second"),Beat.SpawnInterval,.1f);
            TestEqual(TEXT("Final surge retains the dangerous final chapter"),Beat.Chapter,5);
        }
    }
    for(int32 Second=840;Second<900;++Second)
        TestFalse(TEXT("Every second of the final minute excludes recovery"),RogueEncounterDirector::Evaluate(Second,900.f,77).bRecovery);
    RogueFinalSurgeTests::FFixture F;if(!TestTrue(TEXT("Isolated final surge world"),F.Initialize()))return false;
    auto* M=F.Mode;M->bPowerEncounterScheduleActive=false;M->bMinibossEncounterStarted=true;
    M->ShieldRingDelivered[0]=M->ShieldRingDelivered[1]=true; // This fixture isolates ambient surge throughput.
    M->NextEliteTime=1000.f;M->MaximumEnemies=180;M->EncounterGraceUntil=1000.f;
    for(float Time:{839.f,840.f,880.f,899.f})
    {
        F.Clear();M->RunTime=Time;M->SpawnCountdown=0.f;M->TickEncounterDirector(.2f);
        TestEqual(TEXT("Real scheduler applies surge pressure even across old collection grace"),M->Enemies.Num(),Time>=840.f?8:1);
    }
    M->RunTime=880.f;TSet<int32> Kinds;
    for(int32 Wave=0;Wave<40;++Wave)
    {
        M->TickEncounterDirector(.2f);
        for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&!E->bDead)Kinds.Add(E->Kind);
        TestTrue(TEXT("Dense requested waves never exceed the global cap"),M->Enemies.Num()<=180);
    }
    TestEqual(TEXT("Unopposed final pressure fills the existing actor budget"),M->Enemies.Num(),180);
    TestTrue(TEXT("Surge retains shields, ranged and pursuit enemies instead of only shades"),Kinds.Contains(13)&&Kinds.Contains(7)&&Kinds.Contains(9));
    TestNull(TEXT("Even a direct boss spawn cannot bypass the global actor cap"),M->SpawnEnemy(5));

    F.Clear();M->EncounterGraceUntil=0.f;M->RunTime=849.f;M->NextEliteTime=850.f;
    M->RunSeed=-1942731219; // Deterministically exercises the complete shield-ring reservation.
    const auto Beat=RogueEncounterDirector::Evaluate(M->RunTime,900.f,M->RunSeed);
    TestEqual(TEXT("Reservation fixture selects a shield ring"),int32(Beat.Formation),int32(ERogueEncounterFormation::ShieldRing));
    const int32 RingCount=RogueEnemyFormations::RingReservationCount(F.Hero->Camera->OrthoWidth,
        M->EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind].Radius,RogueEnemyFormations::ViewAspect(M));
    const int32 Reserve=RogueEncounterDirector::FormationKinds(Beat.Formation,Beat.Chapter,RingCount,M->RunTime).Num();
    TestEqual(TEXT("Reservation contains every shield needed to close the current viewport"),Reserve,RingCount);
    if(!F.Fill(178))return false;
    M->SpawnCountdown=0.f;M->TickEncounterDirector(.2f);
    TestEqual(TEXT("An upcoming ring's exclusive allowance preserves the full ordinary surge budget"),M->Enemies.Num(),180);
    TestTrue(TEXT("Complete rings have separate bounded capacity above the ordinary surge"),M->GetShieldRingPopulationLimit()>=180+Reserve&&M->GetShieldRingPopulationLimit()<=180+720);

    F.Clear();M->bPowerEncounterScheduleActive=true;for(float& Attempt:M->NextPowerEncounterAttempt)Attempt=1000.f;M->NextEliteTime=1000.f;
    if(!F.Fill(178))return false;
    M->SpawnCountdown=0.f;M->TickEncounterDirector(.2f);
    TestEqual(TEXT("Scheduled champion capacity does not reduce the ordinary surge budget"),M->Enemies.Num(),180);
    TestEqual(TEXT("Reserved power rewards are neither skipped nor consumed"),M->GetNextPowerEncounterIndex(),0);
    TestEqual(TEXT("Deferred champion placement does not consume an ordinary population slot"),M->GetOrdinaryEnemyPopulationCount(),180);

    F.Clear();M->bPowerEncounterScheduleActive=false;M->Expedition->BeginEncounter(FIntPoint(91,91),ERogueWorldSite::SurvivalTrial,FVector::ZeroVector);
    TestTrue(TEXT("Surge fixture accepts a real world trial"),M->Expedition->HasActiveEncounter());
    for(int32 Wave=0;Wave<20;++Wave){M->SpawnCountdown=0.f;M->TickEncounterDirector(.2f);}
    TestTrue(TEXT("Active trials retain their reduced crowd cap and guardian reservation"),M->Enemies.Num()<=55);
    M->Expedition->FinishEncounter(false);F.Clear();M->bTrialWasActive=false;M->EncounterGraceUntil=0.f;
    auto* Attacker=M->SpawnEnemy(0);auto* Other=M->SpawnEnemy(0);
    M->NextMajorAttackTime=M->NextMinorAttackTime=0.f;
    TestTrue(TEXT("One heavy threat can reserve its warning during surge"),M->TryBeginEnemyAttack(Attacker,1.f,true));
    TestFalse(TEXT("Dense surge cannot stack another heavy attack"),M->TryBeginEnemyAttack(Other,1.f,true));
    TestFalse(TEXT("Dense surge cannot fill a heavy warning with ranged volleys"),M->TryBeginEnemyAttack(Other,.7f,false));

    const FVector Earned(600,0,0);const int64 XP=M->Expedition->SpawnExperience(Earned,5);M->SpawnObols(Earned,7);
    const auto Item=M->Progression->GenerateItem(M->RunRandom,1,ERogueRarity::Common);
    M->SpawnEquipmentPickup(Earned,Item);
    auto* Heart=F.World->SpawnActor<ARoguePickup>(Earned,FRotator::ZeroRotator);Heart->InitializeHeart();
    auto* Hostile=F.World->SpawnActor<ARogueProjectile>();Hostile->Initialize(FVector::ForwardVector,1.f,0,true);
    const int32 Kills=M->Kills;const int64 Outstanding=M->Expedition->GetOutstandingExperience();const int64 Coins=M->Obols->GetOutstandingAmount();
    const int32 GearBefore=M->RunLoot.Num();F.Hero->Health=F.Hero->Stats.MaxHealth*.41f;const float InjuredHealth=F.Hero->Health;
    F.Hero->TryDodge();const int32 Charges=F.Hero->GetDodgeCharges();
    M->RunTime=900.f;M->BeginWardenEncounter();
    if(!TestNotNull(TEXT("Actual arrival creates the Warden after the surge"),M->Boss.Get()))return false;
    TestTrue(TEXT("Independent Warden arrival preserves living enemies and their existing hostile projectiles"),!Attacker->IsActorBeingDestroyed()&&!Other->IsActorBeingDestroyed()&&!Hostile->IsActorBeingDestroyed()&&!Attacker->bDead&&!Other->bDead);
    TestEqual(TEXT("Preserving earlier enemies grants no automatic kill rewards"),M->Kills,Kills);
    TestEqual(TEXT("Warden arrival creates no unearned XP rewards"),M->Expedition->GetOutstandingExperience(),Outstanding);
    TestEqual(TEXT("Warden arrival creates no unearned obols"),M->Obols->GetOutstandingAmount(),Coins);
    TestTrue(TEXT("Previously earned XP remains pending for real attraction travel"),M->Expedition->IsExperiencePending(XP)&&M->Expedition->GetMagnetPendingCount()>0);
    TestEqual(TEXT("Already-earned equipment is secured without replacement drops"),M->RunLoot.Num(),GearBefore+1);
    TestEqual(TEXT("Arrival preserves health attrition"),F.Hero->Health,InjuredHealth);
    TestEqual(TEXT("Arrival preserves spent dodge resources"),F.Hero->GetDodgeCharges(),Charges);
    TestFalse(TEXT("Ground hearts are not automatically consumed as a free heal"),Heart->IsConsumed());
    TestEqual(TEXT("Arrival never automatically grants a power"),M->PowerScrolls->GetCollectedCount(),0);
    TestTrue(TEXT("Deadline boss health combines the retained base with elapsed-time and chapter growth"),FMath::IsNearlyEqual(M->Boss->MaxHealth,27000.f*(1.f+900.f/650.f)*3.f*1.6f,.1f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWardenPhaseMinimumTest,"ProjectRogue.Encounters.WardenBurstCannotSkipMeaningfulPhases",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWardenPhaseMinimumTest::RunTest(const FString&)
{
    RogueFinalSurgeTests::FFixture F;if(!F.Initialize())return false;
    const FVector Position(220,0,0);auto* Boss=F.Mode->SpawnEnemy(5,&Position);if(!Boss)return false;
    F.Mode->Boss=Boss;F.Hero->Stats.MaxHealth=F.Hero->Health=100000.f;
    Boss->TakeHit(100000000.f,false);
    TestEqual(TEXT("Opening burst reaches, but cannot pass, the first phase threshold"),Boss->Health,Boss->MaxHealth*.66f);
    TestFalse(TEXT("An extreme opening hit cannot defeat the Warden"),Boss->bDead);
    int32 CompletedMask=0;float Elapsed=0.f;
    for(int32 Step=0;Step<300&&!Boss->bDead;++Step)
    {
        Boss->Tick(.05f);Elapsed+=.05f;
        if(Boss->HasCompletedWardenPhasePattern())CompletedMask|=1<<(Boss->GetWardenPhase()-1);
        Boss->TakeHit(100000000.f,false);
    }
    TestEqual(TEXT("Even unlimited burst observes one complete attack in every phase"),CompletedMask,7);
    TestTrue(TEXT("Phase minimums end after short real attacks, not long invulnerability gates"),Boss->bDead&&Elapsed<12.f);
    TestTrue(TEXT("The encounter cannot be skipped in a single damage frame"),Elapsed>4.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRealBleedFeedbackTest,"ProjectRogue.CombatText.RealBleedAggregationAndShieldSuppression",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueRealBleedFeedbackTest::RunTest(const FString&)
{
    RogueFinalSurgeTests::FFixture F;if(!F.Initialize())return false;
    auto* Text=F.World->GetSubsystem<URogueCombatTextSubsystem>();if(!TestNotNull(TEXT("Real world feedback subsystem"),Text))return false;
    const FVector FirstAt(700,0,0),SecondAt(900,0,0),ShieldAt(1100,0,0);
    auto* First=F.Mode->SpawnEnemy(0,&FirstAt);auto* Second=F.Mode->SpawnEnemy(0,&SecondAt);
    if(!First||!Second)return false;
    // Large health only keeps these recipients alive for the presentation test.
    First->Health=First->MaxHealth=Second->Health=Second->MaxHealth=10000.f;
    First->TakeHit(20.f,true,1000.f,false,TEXT("Power.Rend"));
    Second->TakeHit(20.f,true,1000.f,false,TEXT("Power.Rend"));
    const float FirstHealth=First->Health,SecondHealth=Second->Health;
    Text->Clear();F.Mode->RunReport->BeginRun(F.Mode);
    for(int32 I=0;I<3;++I){First->Tick(.1f);Second->Tick(.1f);Text->Tick(.1f);}
    TestEqual(TEXT("Actual bleed exceeding the small-hit threshold aggregates once per recipient"),Text->GetEvents().Num(),2);
    TestTrue(TEXT("Feedback batching does not defer or reduce either recipient's damage"),
        FMath::IsNearlyEqual(FirstHealth-First->Health,300.f,.05f)&&FMath::IsNearlyEqual(SecondHealth-Second->Health,300.f,.05f));
    double Displayed=0;for(const auto& Event:Text->GetEvents())Displayed+=Event.Amount;
    TestTrue(TEXT("Accumulated labels equal actual applied bleed"),FMath::IsNearlyEqual(Displayed,600.,.1));
    TestTrue(TEXT("Run attribution retains the same exact periodic damage"),FMath::IsNearlyEqual(F.Mode->RunReport->GetSummary().TotalDamage,600.,.1));
    Text->Tick(.1f);First->Tick(.1f);
    TestEqual(TEXT("A bleed tick after the fixed 350ms window creates a fresh label"),Text->GetEvents().Num(),3);
    auto* Shield=F.Mode->SpawnEnemy(ARogueEnemy::ShieldSkeletonKind,&ShieldAt);if(!Shield)return false;
    Text->Clear();const float BeforeShield=Shield->Shield,BeforeHealth=Shield->Health;
    Shield->TakeHit(10.f,true,0.f,false,TEXT("Weapon.Spear"),NAME_None,0.f,true);
    TestTrue(TEXT("Actual critical shield absorption produces no combat label"),Text->GetEvents().IsEmpty()&&Shield->Shield<BeforeShield&&Shield->Health==BeforeHealth);
    return true;
}
#endif
