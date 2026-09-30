#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEncounterDirector.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "RogueSummon.h"
#include "RogueProjectile.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueArcherScheduleTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;
    FWorld()
    {
        if(!GEngine)return;
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        if(!World)return;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();if(!Mode||!Hero)return;
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->StartRun();
        Mode->SetActorTickEnabled(false);Hero->SetActorTickEnabled(false);Hero->SetActorLocation(FVector::ZeroVector);
        Hero->Camera->SetOrthoWidth(1500.f);Hero->Stats.MaxHealth=Hero->Health=10000.f;
        // Eligibility and complete wave counts use flat ground; terrain placement is covered
        // by the separate world and formation suites and must not make this clock test seeded.
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
    }
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}}
    void Clear(){for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();}
    int32 ArcherCount()const
    {int32 Count=0;for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E)&&!E->IsActorBeingDestroyed()&&E->Kind==7)++Count;return Count;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueArcherSchedulePolicyTest,"ProjectRogue.Encounters.ArchersUnlockAtNinetyActualSeconds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueArcherSchedulePolicyTest::RunTest(const FString&)
{
    TestFalse(TEXT("Hostile archers are unavailable when a run begins"),RogueEncounterDirector::CanSpawnKind(7,0.f));
    TestFalse(TEXT("Hostile archers remain unavailable just before ninety seconds"),RogueEncounterDirector::CanSpawnKind(7,89.99f));
    TestTrue(TEXT("Exactly ninety elapsed seconds unlock hostile archers"),RogueEncounterDirector::CanSpawnKind(7,90.f));
    bool EarlyPoolsClear=true,EarlyFormationsClear=true,CountsPreserved=true,LatePoolIncludesArcher=false;
    for(int32 Seed=0;Seed<64;++Seed)
        for(float Duration:{45.f,90.f,900.f,1800.f})
            for(float Time:{0.f,89.99f,90.f})
            {
                const auto Beat=RogueEncounterDirector::Evaluate(Time,Duration,Seed);
                FRandomStream Random(Seed);
                for(int32 Draw=0;Draw<64;++Draw)
                {
                    const int32 Kind=RogueEncounterDirector::ChooseAmbientKind(Beat,Random);
                    if(Time<90.f)EarlyPoolsClear&=Kind!=7;
                    if(Time==90.f&&Duration==900.f)LatePoolIncludesArcher|=Kind==7;
                }
                for(int32 Pattern=0;Pattern<5;++Pattern)
                {
                    const auto Formation=static_cast<ERogueEncounterFormation>(Pattern);
                    const auto Kinds=RogueEncounterDirector::FormationKinds(Formation,Beat.Chapter,48,Time);
                    if(Time<90.f)EarlyFormationsClear&=!Kinds.Contains(7);
                    CountsPreserved&=Kinds.Num()==RogueEncounterDirector::FormationKinds(Formation,Beat.Chapter,48,90.f).Num();
                }
            }
    TestTrue(TEXT("Every sampled seed and run duration excludes early ambient archers"),EarlyPoolsClear);
    TestTrue(TEXT("Every formation family respects actual elapsed time even in accelerated chapters"),EarlyFormationsClear);
    TestTrue(TEXT("Early melee replacements preserve complete formation counts"),CountsPreserved);
    TestTrue(TEXT("The normal ambient pool includes archers immediately at the unlock"),LatePoolIncludesArcher);
    for(int32 Kind=0;Kind<=ARogueEnemy::WhirlBatKind;++Kind)
    {
        TestEqual(TEXT("Only hostile archer support changes before the unlock"),RogueEncounterDirector::AvailableSupportKind(Kind,0.f),Kind==7?1:Kind);
        TestEqual(TEXT("The complete later roster retains its original kinds"),RogueEncounterDirector::AvailableSupportKind(Kind,90.f),Kind);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueArcherSpawnGateTest,"ProjectRogue.Encounters.ArcherSpawnGateWavesAndAlliedArchers",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueArcherSpawnGateTest::RunTest(const FString&)
{
    RogueArcherScheduleTests::FWorld W;if(!W.Mode||!W.Hero)return false;
    const FVector Position(0,-200,0);
    for(float Time:{0.f,89.99f,90.f})
    {
        W.Clear();W.Mode->RunTime=Time;
        ARogueEnemy* Direct=W.Mode->SpawnEnemy(7,&Position);
        if(Time<90.f)TestNull(TEXT("The central spawn path rejects any early hostile archer request"),Direct);
        else if(!TestNotNull(TEXT("The central path accepts an archer at exactly ninety seconds"),Direct))return false;
        W.Clear();
        TestEqual(TEXT("The complete shield company still spawns before and after the archer unlock"),W.Mode->SpawnEncounterFormation(ERogueEncounterFormation::ShieldCompany),8);
        TestEqual(TEXT("The shield company's rear archers appear only after ninety seconds"),W.ArcherCount(),Time<90.f?0:2);
    }
    W.Clear();W.Mode->RunTime=0.f;
    ARogueSummon* Ally=W.World->SpawnActor<ARogueSummon>();if(!TestNotNull(TEXT("Allied archer fixture"),Ally))return false;
    FRogueSummonRequest Request;Request.Kind=ERogueSummonKind::SkeletonArcher;Request.SourceId=TEXT("Ossuary");
    Ally->Activate(Request,W.Mode,0);
    TestTrue(TEXT("An allied Ossuary skeleton archer remains available at the start of a run"),Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::SkeletonArcher);
    W.Mode->RunTime=90.f;ARogueEnemy* Archer=W.Mode->SpawnEnemy(7,&Position);
    if(!TestNotNull(TEXT("Post-unlock archer combat fixture"),Archer))return false;
    Archer->AttackCountdown=0.f;Archer->Tick(.01f);
    TestTrue(TEXT("A post-unlock archer can warn while a scheduled champion is still pending"),Archer->TelegraphRemaining>.6f);
    TestEqual(TEXT("An ordinary attack cannot consume a pending champion reward"),W.Mode->PowerScrolls->GetDefeatedEncounterCount(),0);
    const FVector LockedAim=Archer->TelegraphTarget;
    W.Hero->SetActorLocation(FVector(200,0,0));Archer->Tick(.1f);
    TestTrue(TEXT("Its existing aimed volley still commits to the warned position"),Archer->TelegraphTarget.Equals(LockedAim));
    Archer->Tick(1.f);int32 Projectiles=0;
    for(TActorIterator<ARogueProjectile> It(W.World);It;++It)if(It->IsHostileProjectile()&&!It->IsActorBeingDestroyed())++Projectiles;
    TestEqual(TEXT("The post-unlock archer retains its ordinary three-arrow volley"),Projectiles,3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueArcherCommanderGateTest,"ProjectRogue.Encounters.CommanderEarlyReinforcementsUseMelee",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueArcherCommanderGateTest::RunTest(const FString&)
{
    for(float Time:{0.f,89.99f,90.f})
    {
        RogueArcherScheduleTests::FWorld W;if(!W.Mode||!W.Hero)return false;W.Mode->RunTime=Time;
        const FVector Position(0,-350,0);ARogueEnemy* Commander=W.Mode->SpawnEnemy(11,&Position);
        if(!TestNotNull(TEXT("Commander reinforcement fixture"),Commander))return false;
        Commander->AttackCountdown=0.f;Commander->Tick(.01f);
        if(!TestTrue(TEXT("The commander gives its real rally warning"),Commander->TelegraphRemaining>1.f))return false;
        Commander->Tick(1.2f);
        TestEqual(TEXT("Early melee fallback preserves both commander reinforcement slots"),W.Mode->Enemies.Num(),3);
        TestEqual(TEXT("A commander cannot introduce early archers but retains mixed support after unlock"),W.ArcherCount(),Time<90.f?0:1);
    }
    return true;
}
#endif
