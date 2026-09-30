#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RoguePowerScrolls.h"
#include "RogueEncounterDirector.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RoguePickup.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerEncounterScheduleTest,"ProjectRogue.Powers.FourEncounterScrollScheduleAndRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerEncounterScheduleTest::RunTest(const FString&)
{
    const float Times[]={90.f,300.f,450.f,630.f};
    for(int32 I=0;I<4;++I)
    {
        TestEqual(TEXT("Authored power encounter time"),RogueEncounterDirector::PowerEncounterTime(I,900.f),Times[I]);
        TestEqual(TEXT("Short runs preserve encounter proportions"),RogueEncounterDirector::PowerEncounterTime(I,90.f),Times[I]*.1f);
        if(I==1)continue;
        const auto Kinds=RogueEncounterDirector::FormationKinds(RogueEncounterDirector::PowerEncounterFormation(I),5,48,900.f);
        TestEqual(TEXT("Every designated escort contains exactly one elite"),Kinds.FilterByPredicate([](int32 Kind){return ARogueEnemy::IsEliteKind(Kind);}).Num(),1);
        TestTrue(TEXT("Elite is created before its escort"),ARogueEnemy::IsEliteKind(Kinds[0]));
    }
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated schedule world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
    Hero->Camera->SetOrthoWidth(1500.f);Mode->SpawnCountdown=10000.f;
    Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=0.f;Mode->EliteLootChance=1.f;
    auto* Scrolls=Mode->PowerScrolls.Get();
    TestEqual(TEXT("A descent plans exactly six rewards"),Scrolls->GetRecordCount(),6);
    TestTrue(TEXT("Two exploration rewards exist before any enemies die"),Scrolls->IsAvailable(Scrolls->GetExplorationRewardId(0))&&Scrolls->IsAvailable(Scrolls->GetExplorationRewardId(1)));
    TestEqual(TEXT("Planning rewards does not collect them"),Scrolls->GetCollectedCount(),0);
    const int64 FirstId=Scrolls->GetEncounterRewardId(0);

    // A real accepted trial cannot postpone a designated champion's own clock.
    FVector SitePosition;bool Found=false;
    for(int32 Radius=1;Radius<=8&&!Found;++Radius)for(int32 X=-Radius;X<=Radius&&!Found;++X)for(int32 Y=-Radius;Y<=Radius&&!Found;++Y)
    {
        ERogueWorldSite Kind;FVector Relative;
        if(URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,Relative)&&Kind==ERogueWorldSite::TempleTrial)
        {SitePosition=FVector(X*ARogueArena::ChunkSize,Y*ARogueArena::ChunkSize,0)+Relative;Found=true;}
    }
    if(!TestTrue(TEXT("A real temple trial is available for the independent-clock fixture"),Found))return false;
    Hero->SetActorLocation(SitePosition);Arena->RefreshStreaming(SitePosition,true);Mode->Expedition->RefreshPresentation();
    Mode->RunTime=80.f;Mode->InteractWorld();Mode->ChooseWorldInteraction(0);
    if(!TestTrue(TEXT("Public interaction accepts the trial"),Mode->Expedition->HasActiveEncounter()))return false;
    Mode->RunTime=150.f;Mode->TickEncounterDirector(0.f);
    auto* First=Mode->GetPowerEncounterEnemy(0);
    if(!TestNotNull(TEXT("The overdue first champion arrives during the live trial"),First))return false;
    TestTrue(TEXT("Champion arrival preserves the accepted trial and its unearned reward"),Mode->Expedition->HasActiveEncounter()&&Scrolls->GetDefeatedEncounterCount()==0);
    TArray<ARogueEnemy*> Guardians;
    for(ARogueEnemy* Enemy:Mode->Enemies)if(Mode->Expedition->IsEncounterEnemy(Enemy))Guardians.Add(Enemy);
    for(auto* Enemy:Guardians)Enemy->DefeatByOdynLightning();
    TestFalse(TEXT("Trial guardians complete the real objective"),Mode->Expedition->HasActiveEncounter());
    Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("Trial collection grace preserves the already scheduled champion"),Mode->EncounterGraceUntil>=158.f&&Mode->GetPowerEncounterEnemy(0)==First&&!First->bDead);

    // The schedule fixture is flat from here; placement geometry is independently
    // covered by the formation tests. No living actors are evicted by production code.
    auto ClearEnemies=[&]() {for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy))Enemy->Destroy();Mode->Enemies.Reset();};
    const auto LostChampion=TWeakObjectPtr<ARogueEnemy>(First);ClearEnemies();Arena->Destroy();Hero->SetActorLocation(FVector::ZeroVector);
    Mode->RunTime=159.f;
    const float Attempt=Mode->NextPowerEncounterAttempt[0];Mode->Phase=ERoguePhase::Paused;Mode->Tick(30.f);Mode->TickEncounterDirector(30.f);
    TestTrue(TEXT("Pause holds the run clock, independent retry and actor count"),Mode->RunTime==159.f&&Mode->NextPowerEncounterAttempt[0]==Attempt&&Mode->Enemies.IsEmpty());
    Mode->Phase=ERoguePhase::Playing;Mode->MaximumEnemies=180;Mode->RunTime=161.f;
    const FVector Crowd(1000,0,0);
    for(int32 I=0;I<Mode->GetEnemyPopulationLimit();++I)if(!Mode->SpawnEnemy(0,&Crowd))return false;
    Mode->TickEncounterDirector(0.f);
    First=Mode->GetPowerEncounterEnemy(0);
    if(!TestNotNull(TEXT("A missing champion retries in its scheduled allowance even with all ordinary slots occupied"),First))return false;
    TestEqual(TEXT("Champion retry preserves the full ordinary crowd"),Mode->GetOrdinaryEnemyPopulationCount(),180);
    TestEqual(TEXT("First designated reward uses the bronze company elite"),First->Kind,4);
    TestTrue(TEXT("Replacing a removed actor cannot award or advance its reward"),First!=LostChampion.Get()&&Scrolls->GetEncounterRewardId(0)==FirstId&&Scrolls->GetDefeatedEncounterCount()==0);
    Mode->RunTime=299.f;Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("A living champion retains its identity and Asterion never arrives before his own cue"),Mode->GetPowerEncounterEnemy(0)==First&&!Mode->Miniboss&&Scrolls->GetEncounterRewardId(0)==FirstId);

    auto GearCount=[&]() {int32 Count=0;for(TActorIterator<ARoguePickup> It(World);It;++It)if(It->bEquipment&&!It->IsActorBeingDestroyed())++Count;return Count;};
    auto DefeatDesignated=[&](int32 Index,ARogueEnemy* Enemy)
    {
        const int32 Gear=GearCount(),Kills=Mode->Kills;
        const int64 Coins=Mode->Obols->GetOutstandingAmount(),XP=Mode->Expedition->GetOutstandingExperience();
        const int32 ExpectedCoins=Enemy->Kind==ARogueEnemy::MinibossKind?30:14;
        Enemy->DefeatByOdynLightning();
        TestTrue(TEXT("Designated defeat earns its one logical scroll and normal kill"),Scrolls->IsEncounterDefeated(Index)&&Mode->Kills==Kills+1);
        TestEqual(TEXT("Designated gear is replaced even with guaranteed equipment chance"),GearCount(),Gear);
        TestEqual(TEXT("Normal elite obols remain unchanged"),Mode->Obols->GetOutstandingAmount(),Coins+ExpectedCoins);
        TestTrue(TEXT("Normal elite XP remains on the battlefield"),Mode->Expedition->GetOutstandingExperience()>XP);
        const int64 AfterXP=Mode->Expedition->GetOutstandingExperience();
        Mode->EnemyDefeated(Enemy);Enemy->DefeatByOdynLightning();
        TestTrue(TEXT("Repeated defeat callbacks cannot duplicate scrolls, kills, coins or XP"),Scrolls->GetDefeatedEncounterCount()==Index+1&&Mode->Kills==Kills+1&&
            Mode->Obols->GetOutstandingAmount()==Coins+ExpectedCoins&&Mode->Expedition->GetOutstandingExperience()==AfterXP&&GearCount()==Gear);
    };
    DefeatDesignated(0,First);
    Mode->RunTime=300.f;Mode->TickEncounterDirector(0.f);
    auto* Bull=Mode->GetPowerEncounterEnemy(1);
    if(!TestNotNull(TEXT("Asterion arrives on time despite the previous champion's collection grace"),Bull))return false;
    TestTrue(TEXT("Second designated actor is the named miniboss"),Bull==Mode->Miniboss&&Bull->Kind==ARogueEnemy::MinibossKind);
    DefeatDesignated(1,Bull);

    // Missed cues keep separate identities; none can hold the final clock hostage.
    Mode->RunTime=901.f;Mode->TickEncounterDirector(0.f);
    // A crowded formation can reject its own first placement. Exercise bounded
    // real retry clocks without defeating, moving or removing earlier actors.
    for(int32 Retry=1;Retry<=16&&(!Mode->GetPowerEncounterEnemy(2)||!Mode->GetPowerEncounterEnemy(3)||!IsValid(Mode->Boss));++Retry)
    {Mode->RunTime=901.f+Retry*1.01f;Mode->TickEncounterDirector(0.f);}
    auto* Third=Mode->GetPowerEncounterEnemy(2);
    if(!TestNotNull(TEXT("The missed third champion still arrives after fifteen minutes"),Third))return false;
    auto* Fourth=Mode->GetPowerEncounterEnemy(3);
    if(!TestNotNull(TEXT("The fourth designated champion arrives once"),Fourth))return false;
    TestTrue(TEXT("Both missed champions arrive with the Warden and preserve their distinct kinds"),Third->Kind==11&&Fourth->Kind==10&&IsValid(Mode->Boss)&&!Mode->Boss->bDead);
    DefeatDesignated(2,Third);DefeatDesignated(3,Fourth);
    TestTrue(TEXT("All four actual defeats earn rewards without automatically collecting them"),Mode->HasCompletedPowerEncounters()&&Scrolls->GetCollectedCount()==0&&Scrolls->GetDefeatedEncounterCount()==4);
    Mode->RunTime=919.f;Mode->TickEncounterDirector(0.f);
    TestNotNull(TEXT("The Warden arrives without requiring any reward collection"),Mode->Boss.Get());

    // Release just one ordinary test actor so the separate ordinary loot rule
    // can be tested without borrowing any scheduled encounter capacity.
    for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E)&&E->Kind==0){Mode->Enemies.Remove(E);E->Destroy();break;}
    const FVector OrdinaryPosition(1000,0,0);auto* Ordinary=Mode->SpawnEnemy(4,&OrdinaryPosition);
    if(!TestNotNull(TEXT("Ordinary elite for the independent loot rule"),Ordinary))return false;
    const int32 GearBefore=GearCount(),RewardsBefore=Scrolls->GetDefeatedEncounterCount();Ordinary->DefeatByOdynLightning();
    TestTrue(TEXT("Ordinary elites retain their equipment and cannot add a seventh opportunity"),GearCount()==GearBefore+1&&Scrolls->GetDefeatedEncounterCount()==RewardsBefore&&Scrolls->GetRecordCount()==6);
    Mode->ActivePowerScrollId=FirstId;Mode->ClearRunActors();
    TestTrue(TEXT("Run cleanup releases every binding, reservation and reward"),Mode->PowerEncounterEnemies.IsEmpty()&&Mode->ActivePowerScrollId==0&&Scrolls->GetRecordCount()==0&&!Mode->bPowerEncounterScheduleActive);

    // Difficulty can add ordinary encounters but never advances the authored power cue.
    for(float Frequency:{1.f,2.f,4.f})
    {
        Mode->EndRun(false);Mode->ReturnToPreparation();
        Mode->RunDuration=90.f;Mode->StartRun();Mode->SpawnCountdown=10000.f;Mode->NextEliteTime=BIG_NUMBER;
        TestTrue(TEXT("A real restarted run reactivates its fresh reward schedule"),Mode->bPowerEncounterScheduleActive&&Scrolls->GetRecordCount()==6&&Mode->GetNextPowerEncounterIndex()==0);
        Mode->RunDifficulty.EliteFrequencyMultiplier=Frequency;
        Mode->RunTime=8.9f;Mode->TickEncounterDirector(0.f);TestNull(TEXT("Difficulty does not advance the first power cue"),Mode->GetPowerEncounterEnemy(0));
        Mode->RunTime=9.f;Mode->TickEncounterDirector(0.f);
        TestNotNull(TEXT("Every difficulty receives the same proportional first champion"),Mode->GetPowerEncounterEnemy(0));
        TestTrue(TEXT("New run IDs reject stale reward identity"),Scrolls->GetEncounterRewardId(0)!=FirstId&&!Scrolls->IsReserved(FirstId));
    }
    return true;
}
#endif
