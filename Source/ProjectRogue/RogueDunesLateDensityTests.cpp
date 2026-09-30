#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEncounterDirector.h"
#include "RogueMaps.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "RoguePursuit.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesLateDensityTest,"ProjectRogue.AshenDunes.LateDensityRampPlacementScarcityAndDeadline",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesLateDensityTest::RunTest(const FString&)
{
    for(int32 Seed:{714,271828})for(float Difficulty:{1.f,1.5f})
    {
        for(float Time:{0.f,60.f,180.f,840.f,899.99f})
        {
            const auto Before=RogueEncounterDirector::Evaluate(Time,1200.f,Seed,Difficulty,true,false);
            const auto After=RogueEncounterDirector::Evaluate(Time,1200.f,Seed,Difficulty,true,true);
            TestEqual(TEXT("First fifteen minutes preserve the exact spawn interval"),After.SpawnInterval,Before.SpawnInterval);
            TestEqual(TEXT("First fifteen minutes preserve wave size"),After.GroupSize,Before.GroupSize);
            TestEqual(TEXT("First fifteen minutes preserve collection windows"),After.bRecovery,Before.bRecovery);
        }
        for(float Time:{899.f,930.f,1020.f,1140.f,1199.f})
        {
            const auto ShoresBefore=RogueEncounterDirector::Evaluate(Time,900.f,Seed,Difficulty,false,false);
            const auto ShoresAfter=RogueEncounterDirector::Evaluate(Time,900.f,Seed,Difficulty,false,true);
            TestEqual(TEXT("Shores pacing is unchanged by the Dunes opt-out"),ShoresAfter.SpawnInterval,ShoresBefore.SpawnInterval);
            TestEqual(TEXT("Shores formation identity is unchanged"),int32(ShoresAfter.Formation),int32(ShoresBefore.Formation));
        }
        for(int32 Second=900;Second<1200;++Second)
        {
            const auto Beat=RogueEncounterDirector::Evaluate(Second,1200.f,Seed,Difficulty,true,true);
            TestFalse(TEXT("The final five minutes contain no draining recovery window"),Beat.bRecovery);
            TestTrue(TEXT("Each late request is one bounded group"),Beat.GroupSize>=3&&Beat.GroupSize<=8);
            TestTrue(TEXT("Late ordinary pressure stays continuous"),Beat.SpawnInterval<.25f);
        }
    }
    TestEqual(TEXT("Late density starts unchanged at the boundary"),RogueMaps::DunesLateDensityMultiplier(900.f),1.f);
    TestEqual(TEXT("Opening thirty-second ramp reaches two times"),RogueMaps::DunesLateDensityMultiplier(930.f),2.f);
    TestEqual(TEXT("Seventeen minutes reaches two and a half times"),RogueMaps::DunesLateDensityMultiplier(1020.f),2.5f);
    TestEqual(TEXT("Nineteen minutes reaches three times"),RogueMaps::DunesLateDensityMultiplier(1140.f),3.f);
    for(int32 Second=900;Second<1200;++Second)
    {
        const float A=RogueMaps::DunesLateDensityMultiplier(Second),B=RogueMaps::DunesLateDensityMultiplier(Second+1);
        TestTrue(TEXT("The density ramp has no downward steps or large jumps"),B>=A&&B-A<.051f);
    }
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated Dunes pressure world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* M=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    M->Hero=Hero;M->Progression=URogueProgression::CreateTransientProfile(GI);
    M->Progression->RecordExpeditionVictory(RogueMaps::Shores());M->SelectExpedition(RogueMaps::Dunes());M->StartRun();
    if(!TestTrue(TEXT("Fixture starts the real twenty-minute desert run"),M->Phase==ERoguePhase::Playing&&M->RunDuration==1200.f))return false;
    for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy(); // Geometry has a paired real-terrain audit.
    Hero->SetActorLocation(FVector::ZeroVector);Hero->Camera->SetOrthoWidth(1500.f);
    M->bPowerEncounterScheduleActive=false;M->bMinibossEncounterStarted=true;M->NextEliteTime=BIG_NUMBER;
    M->ShieldRingDelivered[0]=M->ShieldRingDelivered[1]=true;
    M->ShieldPincerDelivered[0]=M->ShieldPincerDelivered[1]=true;
    M->EncounterGraceUntil=0.f;
    const auto Clear=[&]()
    {const auto Copy=M->Enemies;for(ARogueEnemy* E:Copy)if(IsValid(E))E->Destroy();M->Enemies.Reset();M->DunesLateRewardFactors.Reset();};
    for(float Difficulty:{1.f,1.5f})
    {
        M->RunDifficulty.OrdinarySpawnRateMultiplier=Difficulty;M->MaximumEnemies=360;
        for(float Time:{899.f,930.f,1020.f,1140.f})
        {
            M->RunTime=Time;M->bDunesLatePressureEnabled=false;
            const int32 Baseline=M->GetEnemyPopulationLimit();
            TestEqual(TEXT("Baseline captures the preceding build's ordinary cap"),Baseline,FMath::RoundToInt(414.f*Difficulty));
            M->bDunesLatePressureEnabled=true;
            TestEqual(TEXT("New capacity stacks once with the existing difficulty modifier"),M->GetEnemyPopulationLimit(),
                FMath::RoundToInt(FMath::RoundToInt(414.f*RogueMaps::DunesLateDensityMultiplier(Time))*Difficulty));
        }
    }
    M->RunDifficulty.OrdinarySpawnRateMultiplier=1.f;M->RunTime=960.f;M->DunesLateRandom.Initialize(714);
    {
        M->RunTime=942.f; // This was a one-enemy collection window in 0.21.3.
        const auto Before=RogueEncounterDirector::Evaluate(M->RunTime,1200.f,M->RunSeed,1.f,true,false);
        const auto After=RogueEncounterDirector::Evaluate(M->RunTime,1200.f,M->RunSeed,1.f,true,true);
        TestTrue(TEXT("Scarcity fixture crosses a real old collection window"),Before.bRecovery&&!After.bRecovery);
        auto* Ambient=M->SpawnEnemy(ARogueEnemy::DuneHopliteKind);
        if(!TestNotNull(TEXT("A replacement quiet-window enemy arrives"),Ambient))return false;
        const float Factor=M->GetDunesLateRewardFactor(Ambient);
        const float BeforeRate=Before.GroupSize/Before.SpawnInterval,AfterRate=After.GroupSize/After.SpawnInterval;
        TestTrue(TEXT("Replacing a quiet window captures its full increase in requested throughput"),
            FMath::IsNearlyEqual(Factor,AfterRate/BeforeRate,.0001f)&&Factor>RogueMaps::DunesLateDensityMultiplier(M->RunTime));
        TestTrue(TEXT("Quiet-window gear expectation remains equal to the preceding rate"),FMath::IsNearlyEqual(
            AfterRate*RogueLootScarcity::DensityAdjusted(M->LootChance,Factor),BeforeRate*M->LootChance,.00001f));
        TestTrue(TEXT("Quiet-window healing expectation remains equal to the preceding rate"),FMath::IsNearlyEqual(
            AfterRate*RogueLootScarcity::DensityAdjusted(M->HeartDropChance,Factor),BeforeRate*M->HeartDropChance,.00001f));
        const FVector At(1100,0,0);
        auto* Champion=M->SpawnEnemy(ARogueEnemy::SpearCommanderKind,&At);
        auto* Escort=M->SpawnEnemy(ARogueEnemy::DuneHopliteKind,&At);
        if(!TestNotNull(TEXT("Existing champion remains spawnable"),Champion)||!TestNotNull(TEXT("Existing located escort remains spawnable"),Escort))return false;
        TestEqual(TEXT("Champion reward chances are excluded from late normalization"),M->GetDunesLateRewardFactor(Champion),1.f);
        TestEqual(TEXT("Scheduled escort reward chances are excluded from late normalization"),M->GetDunesLateRewardFactor(Escort),1.f);
        TestEqual(TEXT("Scheduled ordinary bodies do not silently become veteran variants"),int32(Escort->GetDunesLateVariant()),int32(ERogueDunesLateVariant::None));
        M->bDunesLatePressureEnabled=false;auto* Baseline=M->SpawnEnemy(ARogueEnemy::DuneHopliteKind);
        if(!TestNotNull(TEXT("The paired old baseline still spawns"),Baseline))return false;
        TestEqual(TEXT("The paired baseline retains the old reward factor"),M->GetDunesLateRewardFactor(Baseline),1.f);
        TestEqual(TEXT("The paired baseline has no veteran variants"),int32(Baseline->GetDunesLateVariant()),int32(ERogueDunesLateVariant::None));
        M->bDunesLatePressureEnabled=true;M->RunTime=960.f;
    }
    for(float Width:{1030.f,1800.f})
    {
        Clear();Hero->Camera->SetOrthoWidth(Width);int32 Variants=0;
        for(int32 I=0;I<48;++I)
        {
            auto* E=M->SpawnEnemy(I%2?ARogueEnemy::DuneHopliteKind:ARogueEnemy::EmberLamiaKind);
            if(!TestNotNull(TEXT("An ambient enemy finds an off-screen arrival"),E))return false;
            TestTrue(TEXT("The full elevated sprite begins outside the viewport"),FRoguePursuit::IsOutsideView(Hero,E->GetActorLocation(),140.f));
            TestTrue(TEXT("Each arrival is on clear reachable ground"),ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,M)&&
                FVector::Dist2D(ARogueArena::ResolveMovement(E->GetActorLocation(),Hero->GetActorLocation(),E->CollisionRadius,M),Hero->GetActorLocation())<E->CollisionRadius+8.f);
            Variants+=E->GetDunesLateVariant()!=ERogueDunesLateVariant::None?1:0;
            TestEqual(TEXT("Ambient variants keep ordinary reward identity"),ARogueEnemy::IsEliteKind(E->Kind),false);
            const float Captured=M->GetDunesLateRewardFactor(E);
            M->RunTime=1200.f;TestEqual(TEXT("Scarcity weight survives a kill delayed until the boss"),M->GetDunesLateRewardFactor(E),Captured);M->RunTime=960.f;
            TestTrue(TEXT("Extra density does not multiply ordinary gear expectation"),FMath::IsNearlyEqual(
                RogueLootScarcity::DensityAdjusted(M->LootChance,Captured)*Captured,M->LootChance,1.e-8f));
            TestTrue(TEXT("Extra density does not multiply heart expectation"),FMath::IsNearlyEqual(
                RogueLootScarcity::DensityAdjusted(M->HeartDropChance,Captured)*Captured,M->HeartDropChance,1.e-8f));
        }
        TestTrue(TEXT("The deterministic mixed wave includes both ordinary and upgraded enemies"),Variants>0&&Variants<24);
    }
    Clear();Hero->Camera->SetOrthoWidth(1500.f);M->MaximumEnemies=20;M->RunTime=1170.f;M->SpawnCountdown=0.f;
    M->TickEncounterDirector(30.f);
    TestEqual(TEXT("A long frame produces only one wave"),M->Enemies.Num(),8);
    M->TickEncounterDirector(.00001f);TestEqual(TEXT("No missed waves are stored for the next frame"),M->Enemies.Num(),8);
    for(int32 I=0;I<60;++I){M->SpawnCountdown=0.f;M->TickEncounterDirector(.1f);}
    TestEqual(TEXT("Actual ambient spawning reaches the expanded cap"),M->GetOrdinaryEnemyPopulationCount(),69);
    TestNull(TEXT("Direct ambient requests obey the same cap"),M->SpawnEnemy(0));
    const int32 BeforeDeadline=M->Enemies.Num();M->RunTime=1200.f;M->SpawnCountdown=-100.f;M->TickEncounterDirector(.1f);
    if(!TestNotNull(TEXT("Talos arrives on its own deadline with a full surviving host"),M->Boss.Get()))return false;
    TestEqual(TEXT("Talos arrival creates no ambient catch-up wave"),M->Enemies.Num(),BeforeDeadline+1);
    TestEqual(TEXT("Boss support returns to the ordinary Dunes cap"),M->GetEnemyPopulationLimit(),23);
    TestEqual(TEXT("Existing late enemies are preserved during boss arrival"),M->GetOrdinaryEnemyPopulationCount(),BeforeDeadline);
    TestEqual(TEXT("Late variants add no acquisition opportunities"),M->PowerScrolls->GetRecordCount(),6);
    TestEqual(TEXT("Spawning the entire host does not grant a scroll"),M->PowerScrolls->GetCollectedCount(),0);
    M->ClearRunActors();TestTrue(TEXT("Run reset clears captured late reward factors"),M->DunesLateRewardFactors.IsEmpty());
    return true;
}
#endif
