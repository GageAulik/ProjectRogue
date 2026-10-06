#if WITH_DEV_AUTOMATION_TESTS
#include "RogueCausewaySchedule.h"
#include "RogueCausewayWorld.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayScheduleTest,"ProjectRogue.Causeway.Schedule.IndependentEventsBoundariesAndReset",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayScheduleTest::RunTest(const FString& Parameters)
{
    // Exercise the full roster distribution at each real-clock boundary, including the preceding frame.
    for(float Time:{1199.99f,1200.f,1499.99f,1500.f})
    {
        FRandomStream Random(61427);bool SawVeteran=false,SawApex=false;
        for(int32 I=0;I<1000;++I)
        {
            const int32 Kind=RogueCausewaySchedule::AmbientKind(Time,Random);
            const bool Veteran=Kind>=ARogueEnemy::GorgonSeerKind&&Kind<=ARogueEnemy::GraveCantorKind;
            const bool Apex=Kind>=ARogueEnemy::ErinysExecutionerKind&&Kind<=ARogueEnemy::EclipseHierophantKind;
            TestTrue(TEXT("Ambient roster contains only this chapter's ordinary families"),Kind>=25&&Kind<=36);
            TestFalse(TEXT("Veteran family is excluded before twenty minutes"),Time<1200.f&&Veteran);
            TestFalse(TEXT("Apex family is excluded before twenty-five minutes"),Time<1500.f&&Apex);
            SawVeteran|=Veteran;SawApex|=Apex;
        }
        TestEqual(TEXT("Veteran family enters its real-clock pool on time"),SawVeteran,Time>=1200.f);
        TestEqual(TEXT("Apex family enters its real-clock pool on time"),SawApex,Time>=1500.f);
    }
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Native Causeway schedule world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    if(!Mode||!Hero||!Arena)return false;
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);
    TestTrue(TEXT("Fixture records its prerequisite through the real profile API"),Mode->Progression->RecordExpeditionVictory(TEXT("AshenDunes")));
    TestTrue(TEXT("Unlocked chapter is selected through the real embark API"),Mode->SelectExpedition(TEXT("MourningCauseway")));
    Mode->StartRun();Hero->Camera->SetOrthoWidth(1500.f);
    const FVector DistantCourt(104448,0,0);
    Hero->SetActorLocation(Arena->ToLocalPosition(DistantCourt));Arena->RebaseIfNeeded();Arena->RefreshStreaming(Hero->GetActorLocation(),true);
    Mode->MaximumEnemies=32;Mode->SpawnCountdown=10000.f;Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=0.f;
    TestTrue(TEXT("StartRun installs the third map and its thirty-minute duration"),Mode->IsMourningCauseway()&&Arena->IsCausewayMap()&&Mode->RunDuration==1800.f);
    auto* Scrolls=Mode->PowerScrolls.Get();
    if(!TestNotNull(TEXT("Chapter owns the ordinary six-reward ledger"),Scrolls))return false;
    TestEqual(TEXT("There are six total power acquisitions"),Scrolls->GetRecordCount(),6);
    TestTrue(TEXT("Both exploration Scrolls are available from the start"),Scrolls->IsAvailable(Scrolls->GetExplorationRewardId(0))&&Scrolls->IsAvailable(Scrolls->GetExplorationRewardId(1)));
    const FVector OrdinaryPosition=Arena->ToLocalPosition(DistantCourt-FVector(4000,0,0));
    const auto FillOrdinary=[&]()
    {
        const int32 Target=Mode->GetEnemyPopulationLimit();
        for(int32 Attempts=0;Attempts<Target&&Mode->GetOrdinaryEnemyPopulationCount()<Target;++Attempts)
            if(!Mode->SpawnEnemy(ARogueEnemy::OathboundHopliteKind,&OrdinaryPosition))return false;
        return Mode->GetOrdinaryEnemyPopulationCount()==Target;
    };
    TArray<TWeakObjectPtr<ARogueEnemy>> Champions;
    for(int32 I=0;I<4;++I)
    {
        const float Due=RogueCausewaySchedule::ChampionTime(I);Mode->RunTime=Due-.01f;
        TestTrue(TEXT("Ordinary budget is filled before the independent event"),FillOrdinary());Mode->TickEncounterDirector(0.f);
        TestNull(TEXT("Champion cannot arrive before its own cue"),Mode->GetPowerEncounterEnemy(I));
        Mode->RunTime=Due;Mode->TickEncounterDirector(0.f);
        auto* Champion=Mode->GetPowerEncounterEnemy(I);
        if(!TestNotNull(TEXT("Reserved champion arrives with ordinary budget full and every earlier champion alive"),Champion))return false;
        Champions.Add(Champion);
        TestEqual(TEXT("Designated champion uses its distinct authored archetype"),Champion->Kind,ARogueEnemy::OathbreakerCaptainKind+I);
        for(int32 Earlier=0;Earlier<=I;++Earlier)TestTrue(TEXT("Later schedules do not replace or require earlier champion deaths"),Champions[Earlier].IsValid()&&!Champions[Earlier]->bDead&&Mode->GetPowerEncounterEnemy(Earlier)==Champions[Earlier].Get());
        TestEqual(TEXT("Spawning a champion does not grant its reward"),Scrolls->GetDefeatedEncounterCount(),0);
        TestTrue(TEXT("A far-travel champion arrives near the actual player on real bridge floor"),
            FVector::Dist2D(Champion->GetActorLocation(),Hero->GetActorLocation())<3000.&&RogueCausewayWorld::IsWalkable(Arena->ToLogicalPosition(Champion->GetActorLocation()),Champion->CollisionRadius));
    }
    int32 Processions=0;
    for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy)&&Enemy->IsFuneralProcessionMember())
    {
        ++Processions;
        TestTrue(TEXT("Both far processions converge on the event's captured logical court"),Arena->ToLogicalPosition(Enemy->GetFormationSnapshot().Anchor).Equals(DistantCourt,.01));
    }
    TestEqual(TEXT("Far placement still delivers exactly two complete processions"),Processions,2*RogueCausewaySchedule::ProcessionMembers);
    const int32 ActorsBeforeRebase=Mode->Enemies.Num();
    Hero->SetActorLocation(Arena->ToLocalPosition(DistantCourt+FVector(32768,0,0)));
    Arena->RebaseIfNeeded();Arena->RefreshStreaming(Hero->GetActorLocation(),true);
    Mode->RunTime=1021.f;Mode->TickCausewayProcessions();
    TestEqual(TEXT("A routine rebase and revisit cannot redeliver completed procession slots"),Mode->Enemies.Num(),ActorsBeforeRebase);
    for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy)&&Enemy->IsFuneralProcessionMember())
        TestTrue(TEXT("A live formation and its persistent logical anchor survive routine rebasing together"),Arena->ToLogicalPosition(Enemy->GetFormationSnapshot().Anchor).Equals(DistantCourt,.01));
    Mode->RunTime=1320.f;TestTrue(TEXT("Fill the veteran-stage ordinary budget"),FillOrdinary());Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("First late elite arrives independently"),Mode->CausewayExtraDelivered[0]);
    Mode->RunTime=1500.f;Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("Twenty-five minutes starts apex pressure rather than the final boss"),!Mode->bBossSpawned&&!IsValid(Mode->Boss));
    Mode->RunTime=1620.f;TestTrue(TEXT("Fill the apex-stage ordinary budget"),FillOrdinary());Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("Second late elite arrives with all prior major actors alive"),Mode->CausewayExtraDelivered[1]);
    TestEqual(TEXT("Extra late elites cannot create additional power acquisition opportunities"),Scrolls->GetRecordCount(),6);
    Mode->RunTime=1799.99f;TestTrue(TEXT("Ordinary budget is full immediately before the finale"),FillOrdinary());Mode->TickEncounterDirector(0.f);
    TestFalse(TEXT("Aeacus cannot arrive a frame early"),Mode->bBossSpawned);
    const int32 LivingOrdinary=Mode->GetOrdinaryEnemyPopulationCount();
    Mode->RunTime=1800.f;Mode->TickEncounterDirector(0.f);
    if(!TestNotNull(TEXT("Aeacus arrives at thirty minutes despite full ordinary capacity and unfinished elite fights"),Mode->Boss.Get()))return false;
    auto* Boss=Mode->Boss.Get();TestEqual(TEXT("Final actor is Aeacus"),Boss->Kind,ARogueEnemy::AeacusKind);
    TestTrue(TEXT("Aeacus reaches the distant court at the same thirty-minute deadline"),FVector::Dist2D(Boss->GetActorLocation(),Hero->GetActorLocation())<3000.);
    TestEqual(TEXT("Boss arrival never erases the existing crowd"),Mode->GetOrdinaryEnemyPopulationCount(),LivingOrdinary);
    for(int32 I=0;I<4;++I)TestTrue(TEXT("All unpaid champions survive boss arrival"),Champions[I].IsValid()&&!Champions[I]->bDead&&Mode->GetPowerEncounterEnemy(I)==Champions[I].Get());
    const int32 MajorCount=Mode->GetScheduledEncounterPopulationCount(true);
    TestEqual(TEXT("Major reservation supports four Scroll champions, two extra elites and the boss"),MajorCount,7);
    Mode->RunTime=1805.f;for(int32 I=0;I<5;++I)Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("Repeated schedule ticks cannot duplicate the boss or major rewards"),Mode->Boss==Boss&&Mode->GetScheduledEncounterPopulationCount(true)==MajorCount&&Scrolls->GetRecordCount()==6);
    Mode->EndRun(false);Mode->ReturnToPreparation();Mode->StartRun();
    TestTrue(TEXT("Restart clears the finale and late elite delivery state"),Mode->RunTime==0&&!Mode->bBossSpawned&&!Mode->CausewayExtraDelivered[0]&&!Mode->CausewayExtraDelivered[1]);
    for(int32 I=0;I<4;++I)TestNull(TEXT("Restart clears old champion actor handles"),Mode->GetPowerEncounterEnemy(I));
    TestEqual(TEXT("Restart creates exactly six fresh opportunities"),Mode->PowerScrolls->GetRecordCount(),6);
    Hero->SetActorLocation(Arena->ToLocalPosition(-DistantCourt));Arena->RebaseIfNeeded();Arena->RefreshStreaming(Hero->GetActorLocation(),true);
    Mode->RunTime=150.f;Mode->TickEncounterDirector(0.f);
    TestNotNull(TEXT("A new run can deliver its first champion again"),Mode->GetPowerEncounterEnemy(0));
    Processions=0;
    for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy)&&Enemy->IsFuneralProcessionMember())
    {++Processions;TestTrue(TEXT("Reset permits a new procession court beyond the opposite former end"),Arena->ToLogicalPosition(Enemy->GetFormationSnapshot().Anchor).Equals(-DistantCourt,.01));}
    TestEqual(TEXT("Opposite distant court receives only the new run's two formations"),Processions,2*RogueCausewaySchedule::ProcessionMembers);
    // Old miniboss kinds remain minibosses after the final-boss predicate was expanded for Aeacus.
    for(int32 Kind:{ARogueEnemy::MinibossKind,ARogueEnemy::ScorpionMinibossKind})
    {
        const FVector Position=Hero->GetActorLocation()+FVector(2000+Kind*20,0,0);auto* OldMiniboss=Mode->SpawnEnemy(Kind,&Position);
        if(TestNotNull(TEXT("Legacy miniboss fixture spawns"),OldMiniboss))
        {
            for(int32 Attempt=0;Attempt<2&&!OldMiniboss->bDead;++Attempt)OldMiniboss->DefeatByOdynLightning();
            TestTrue(TEXT("Legacy regression actually exercises death"),OldMiniboss->bDead);
        }
        TestTrue(TEXT("Legacy miniboss death cannot trigger a final victory"),Mode->Phase==ERoguePhase::Playing&&!Mode->bVictoryPending);
    }
    return true;
}
#endif
