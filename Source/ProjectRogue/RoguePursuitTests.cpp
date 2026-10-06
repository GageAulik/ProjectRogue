#if WITH_DEV_AUTOMATION_TESTS
#include "RoguePursuit.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RogueSpriteComponent.h"
#include "RogueEncounterDirector.h"
#include "RoguePickup.h"
#include "RogueProjectile.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RoguePursuitTests
{
struct FFixture
{
    UWorld* World=nullptr; ARogueGameMode* Mode=nullptr; ARogueHero* Hero=nullptr; ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if (!GEngine) return false;
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        if (!World) return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
        UGameInstance* Instance=NewObject<UGameInstance>(GEngine); Context.OwningGameInstance=Instance; World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if (!World->SetGameMode(FURL())) return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>(); Hero=World->SpawnActor<ARogueHero>(); Arena=World->SpawnActor<ARogueArena>();
        if (!Mode || !Hero || !Arena) return false;
        World->InitializeActorsForPlay(FURL()); World->BeginPlay();
        Mode->Hero=Hero; Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
        Mode->StartRun(); Hero->Camera->SetOrthoWidth(1030.f); Arena->RefreshStreaming(FVector::ZeroVector,true);
        return true;
    }
    ~FFixture()
    {
        if (World) { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePursuitTest,"ProjectRogue.Encounters.PursuitPreservesIdentityCombatStateAndRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDurabilityTest,"ProjectRogue.Encounters.FixedEliteAndWardenDurability",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueVictoryCollectionTest,"ProjectRogue.Encounters.VictoryWaitsForSafeRewardCollection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRoguePursuitTest::RunTest(const FString& Parameters)
{
    FRoguePursuit Motion;
    for (int32 I=0;I<11;++I) Motion.Observe(FVector(-27.3f*I,0,0),.1f,1500.f);
    TestFalse(TEXT("A short retreat does not trigger re-entry"),Motion.GetSnapshot().bSustainedTravel);
    Motion.Reset();
    for (int32 I=0;I<31;++I) Motion.Observe(FVector(27.3f*I,0,0),.1f,1500.f);
    TestTrue(TEXT("Slowest ordinary movement qualifies at far zoom after sustained straight travel"),Motion.GetSnapshot().bSustainedTravel);
    Motion.Reset();
    for (int32 I=0;I<80;++I) Motion.Observe(FVector(240.f*FMath::Cos(I*.11375f),240.f*FMath::Sin(I*.11375f),0),.1f,1500.f);
    TestFalse(TEXT("Equally slow circling at far zoom does not trigger re-entry"),Motion.GetSnapshot().bSustainedTravel);

    RoguePursuitTests::FFixture F;
    if (!TestTrue(TEXT("Isolated pursuit authority world"),F.Initialize())) return false;
    TArray<ARogueEnemy*> Original;
    for (int32 I=0;I<4;++I)
    {
        // The center bridge lane is dry for every seed, including the farthest victim.
        const FVector Position(-1400.f-I*140.f,0,0);
        Original.Add(F.Mode->SpawnEnemy(I==0?5:0,&Position));
    }
    if (!TestFalse(TEXT("All pursuit victims spawn on the dry bridge lane"),Original.Contains(nullptr))) return false;
    ARogueEnemy* Boss=Original[0]; F.Mode->Boss=Boss;
    Boss->Health=Boss->MaxHealth*.27f; Boss->WardenPhase=3; Boss->BossPattern=2;
    Boss->WardenRecoveryRemaining=.7f; Boss->AttackCountdown=3.25f;
    Boss->SlowRemaining=2.5f; Boss->SlowFraction=.25f; Boss->HexRemaining=1.7f; Boss->HexDamageBonus=.2f;
    Boss->BleedRemaining=2.1f; Boss->BleedPerSecond=3.f; Boss->BleedSourceId=TEXT("Weapon.Bow");
    Boss->BleedSecondarySourceId=TEXT("Power.Rend"); Boss->BleedSecondaryFraction=.4f;
    const float BossHealth=Boss->Health,BossMax=Boss->MaxHealth;
    const uint32 Identity=Boss->GetUniqueID();
    const int32 SeedBefore=F.Mode->ExperienceRandom.GetCurrentSeed();
    const FVector CommittedPosition(-2100,0,0);
    ARogueEnemy* Committed=F.Mode->SpawnEnemy(10,&CommittedPosition);
    if (!TestNotNull(TEXT("Committed attacker spawns on the dry bridge lane"),Committed)) return false;
    Committed->TelegraphRemaining=1.f; Committed->TelegraphTarget=FVector(-1500,0,0);
    const int32 CountBefore=F.Mode->Enemies.Num();
    const auto Advance=[&](int32 Steps)
    {
        for (int32 I=0;I<Steps;++I)
        {
            F.Hero->SetActorLocation(F.Hero->GetActorLocation()+FVector(42,0,0));
            TArray<FVector> Previous;
            for (const ARogueEnemy* Enemy:F.Mode->Enemies) Previous.Add(Enemy->GetActorLocation());
            F.Mode->Pursuit.Tick(F.Mode,.1f);
            TestTrue(TEXT("Every recycle batch stays within three actors"),F.Mode->GetPursuitSnapshot().LastBatchSize<=3);
            for (int32 Index=0;Index<F.Mode->Enemies.Num();++Index)
            {
                const ARogueEnemy* Enemy=F.Mode->Enemies[Index];
                if (Previous[Index].Equals(Enemy->GetActorLocation(),.1f)) continue;
                const float Padding=FMath::Max(Enemy->CollisionRadius+80.f,
                    FMath::Max(Enemy->Sprite->GetSpriteWidth(),Enemy->Sprite->GetSpriteHeight())*.85f+80.f);
                TestTrue(TEXT("Every destination is outside the complete sprite viewport at the moment of re-entry"),
                    FRoguePursuit::IsOutsideView(F.Hero,Enemy->GetActorLocation(),Padding));
                TestTrue(TEXT("Every destination keeps a safe distance from the player"),
                    FVector::Dist2D(Enemy->GetActorLocation(),F.Hero->GetActorLocation())>=650.f);
            }
        }
    };
    F.Mode->Pursuit.Tick(F.Mode,.1f);
    for (int32 I=0;I<50 && F.Mode->GetPursuitSnapshot().BossReentries==0;++I) Advance(1);
    if (!TestEqual(TEXT("The sustained-travel scheduler reuses the existing boss"),F.Mode->GetPursuitSnapshot().BossReentries,1)) return false;
    TestTrue(TEXT("Sustained directional movement recycles the original boss ahead"),Boss->GetActorLocation().X>F.Hero->GetActorLocation().X);
    TestTrue(TEXT("A recycled boss stays completely beyond the expanded viewport"),FRoguePursuit::IsOutsideView(F.Hero,Boss->GetActorLocation(),220.f));
    TestEqual(TEXT("The actor registry does not gain duplicates or replacements"),F.Mode->Enemies.Num(),CountBefore);
    TestEqual(TEXT("Actor identity is retained"),Boss->GetUniqueID(),Identity);
    TestEqual(TEXT("Current health is retained exactly"),Boss->Health,BossHealth);
    TestEqual(TEXT("Maximum health is retained exactly"),Boss->MaxHealth,BossMax);
    TestEqual(TEXT("Boss phase is retained"),Boss->WardenPhase,3);
    TestEqual(TEXT("Boss next attack is retained"),Boss->BossPattern,2);
    TestEqual(TEXT("Attack cooldown is retained"),Boss->AttackCountdown,3.25f);
    TestEqual(TEXT("Recovery cooldown is retained"),Boss->WardenRecoveryRemaining,.7f);
    TestEqual(TEXT("Slow timer is retained"),Boss->SlowRemaining,2.5f);
    TestEqual(TEXT("Hex timer is retained"),Boss->HexRemaining,1.7f);
    TestEqual(TEXT("Bleed timer is retained"),Boss->BleedRemaining,2.1f);
    TestTrue(TEXT("Bleed attribution is retained"),Boss->BleedSourceId==TEXT("Weapon.Bow")&&Boss->BleedSecondarySourceId==TEXT("Power.Rend")&&Boss->BleedSecondaryFraction==.4f);
    TestEqual(TEXT("Recycling grants no kills"),F.Mode->Kills,0);
    TestEqual(TEXT("Recycling grants no XP or consumes its reward RNG"),F.Mode->ExperienceRandom.GetCurrentSeed(),SeedBefore);
    TestTrue(TEXT("Committed windups never teleport"),Committed->GetActorLocation().Equals(CommittedPosition));
    Committed->TelegraphRemaining=0.f; Committed->ChargeRemaining=.5f; Advance(8);
    TestTrue(TEXT("Committed charges never teleport"),Committed->GetActorLocation().Equals(CommittedPosition));
    Committed->ChargeRemaining=0.f; Committed->Sprite->PlayAnimation(ERogueAnimationState::Idle,true); Advance(8);
    TestTrue(TEXT("Completed attacks become eligible on a later bounded batch"),Committed->GetActorLocation().X>F.Hero->GetActorLocation().X);
    const FVector BossAfterFirst=Boss->GetActorLocation();
    Advance(20);
    TestTrue(TEXT("Per-actor cooldown prevents repeated jumps while retreating"),Boss->GetActorLocation().Equals(BossAfterFirst));
    TestTrue(TEXT("Terrain remains clear at a reused actor's destination"),ARogueArena::ResolveMovement(BossAfterFirst,BossAfterFirst,Boss->CollisionRadius+8.f,F.Mode).Equals(BossAfterFirst,.5f));

    const FVector RelativeHistory=F.Mode->Pursuit.History.Last().Position-F.Hero->GetActorLocation();
    const FVector Offset(24576,0,0);
    for (TActorIterator<AActor> It(F.World);It;++It) if (*It!=F.Arena) It->ApplyWorldOffset(Offset,true);
    F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true); F.Arena->RebaseIfNeeded();
    TestTrue(TEXT("World rebasing translates pursuit history with the hero"),
        (F.Mode->Pursuit.History.Last().Position-F.Hero->GetActorLocation()).Equals(RelativeHistory,.01f));
    const int32 BeforePaused=F.Mode->GetPursuitSnapshot().Reentries;
    const float ClockBefore=F.Mode->Pursuit.Clock;
    F.Mode->Phase=ERoguePhase::Paused; F.Mode->Pursuit.Tick(F.Mode,10.f);
    TestEqual(TEXT("Paused menus do not advance pursuit cooldowns"),F.Mode->Pursuit.Clock,ClockBefore);
    TestEqual(TEXT("Paused menus cannot relocate actors"),F.Mode->GetPursuitSnapshot().Reentries,BeforePaused);
    F.Mode->Phase=ERoguePhase::Playing;

    // A crowded forward sector must retain actors and retry, never force a spawn
    // onto the player or reset a live encounter to make placement fit.
    F.Mode->Pursuit.Reset();
    const FVector BlockerPosition=F.Hero->GetActorLocation();
    ARogueEnemy* Blocker=F.Mode->SpawnEnemy(0,&BlockerPosition);
    if (!Blocker) return false;
    Blocker->CollisionRadius=100000.f;
    Blocker->TelegraphRemaining=100.f;
    const FVector BlockedBossPosition=F.Hero->GetActorLocation()-FVector(2000,0,0);
    Boss->SetActorLocation(BlockedBossPosition);
    F.Mode->Pursuit.Tick(F.Mode,.1f); Advance(36);
    TestTrue(TEXT("Occupied destinations trigger bounded retry attempts"),F.Mode->GetPursuitSnapshot().PlacementRetries>0);
    TestTrue(TEXT("Failed placement leaves the same living boss exactly where it was"),Boss->GetActorLocation().Equals(BlockedBossPosition));
    const int32 Retries=F.Mode->GetPursuitSnapshot().PlacementRetries;
    Advance(1);
    TestEqual(TEXT("A failed destination cannot busy-loop retries each frame"),F.Mode->GetPursuitSnapshot().PlacementRetries,Retries);
    F.Mode->Enemies.Remove(Blocker); Blocker->Destroy();
    for (int32 I=0;I<30 && F.Mode->GetPursuitSnapshot().BossReentries==0;++I) Advance(1);
    TestEqual(TEXT("The original boss re-enters once space becomes available"),F.Mode->GetPursuitSnapshot().BossReentries,1);

    ARogueEnemy* Victim=Original[1];
    const int64 XPBefore=F.Mode->Expedition->GetOutstandingExperience();
    Victim->TakeHit(100000.f,false);
    const int64 XPAfter=F.Mode->Expedition->GetOutstandingExperience();
    TestTrue(TEXT("Defeating a recycled enemy pays its original single death reward"),F.Mode->Kills==1&&XPAfter>XPBefore);
    Victim->TakeHit(100000.f,false);
    TestEqual(TEXT("A repeated hit cannot pay a second kill"),F.Mode->Kills,1);
    TestEqual(TEXT("A repeated hit cannot duplicate XP"),F.Mode->Expedition->GetOutstandingExperience(),XPAfter);
    TestFalse(TEXT("Dead actors never re-enter pursuit"),Victim->RelocateForPursuit(FVector::ZeroVector));
    return true;
}

bool FRogueDurabilityTest::RunTest(const FString& Parameters)
{
    RoguePursuitTests::FFixture F;
    if (!F.Initialize()) return false;
    const FVector Position(450,0,0);
    F.Mode->RunTime=0.f;
    ARogueEnemy* Early=F.Mode->SpawnEnemy(10,&Position);
    TestTrue(TEXT("Early minotaur health increases from its prior480 baseline"),Early&&Early->MaxHealth>=720.f);
    F.Mode->RunTime=F.Mode->RunDuration;
    ARogueEnemy* Late=F.Mode->SpawnEnemy(10,&Position);
    const float TimeScale=1.f+F.Mode->RunTime/650.f;
    TestTrue(TEXT("Late elite durability includes stage and chapter growth once"),Late&&FMath::IsNearlyEqual(Late->MaxHealth,720.f*TimeScale*2.55f*1.6f,.1f));
    ARogueEnemy* Boss=F.Mode->SpawnEnemy(5,&Position);
    TestTrue(TEXT("Final Warden health preserves its base with stage, elapsed-time and chapter growth"),Boss&&FMath::IsNearlyEqual(Boss->MaxHealth,27000.f*TimeScale*3.f*1.6f,.1f));
    const float FixedHealth=Boss->MaxHealth;
    F.Hero->Stats.Damage=100000.f;
    ARogueEnemy* SameBoss=F.Mode->SpawnEnemy(5,&Position);
    TestEqual(TEXT("A player's damage output cannot change boss health"),SameBoss->MaxHealth,FixedHealth);
    const float Stages[]={0.f,.5f,1.f};
    const float RegularMultipliers[]={1.45f,1.675f,1.9f};
    for(int32 I=0;I<UE_ARRAY_COUNT(Stages);++I)
    {
        TestTrue(TEXT("Regular durability follows the early, middle and final fixed curve"),
            FMath::IsNearlyEqual(RogueEncounterDirector::DurabilityForStage(0,Stages[I]),RegularMultipliers[I],.00001f));
        F.Mode->RunTime=F.Mode->RunDuration*Stages[I];
        ARogueEnemy* Regular=F.Mode->SpawnEnemy(0,&Position);
        const float ExpectedHealth=30.f*(1.f+F.Mode->RunTime/650.f)*(1.45f+.45f*Stages[I])*(1.f+.6f*FMath::Pow(Stages[I],1.5f));
        TestTrue(TEXT("Spawned shades combine their thirty-health base with elapsed-time, regular-stage and chapter growth"),
            Regular&&FMath::IsNearlyEqual(Regular->MaxHealth,ExpectedHealth,.001f));
    }
    TestEqual(TEXT("Elite durability clamps below the start of the run"),RogueEncounterDirector::DurabilityForStage(4,-100.f),1.7f,.00001f);
    TestEqual(TEXT("Elite durability clamps after the end of the run"),RogueEncounterDirector::DurabilityForStage(11,100.f),2.55f,.00001f);
    return true;
}

bool FRogueVictoryCollectionTest::RunTest(const FString& Parameters)
{
    RoguePursuitTests::FFixture F;
    if (!TestTrue(TEXT("Isolated victory collection authority world"),F.Initialize())) return false;
    const FVector BossPosition=F.Hero->GetActorLocation()+FVector(350,0,0);
    const FVector HostilePosition=F.Hero->GetActorLocation()+FVector(-350,0,0);
    ARogueEnemy* Boss=F.Mode->SpawnEnemy(5,&BossPosition);
    ARogueEnemy* Hostile=F.Mode->SpawnEnemy(0,&HostilePosition);
    if (!Boss || !Hostile || !F.Mode->Expedition) return false;
    F.Mode->Boss=Boss;
    const float EndTime=F.Mode->RunTime;
    // Reward lifecycle fixture starts after all required boss patterns.
    Boss->WardenPhase=3;Boss->bWardenPhasePatternComplete=true;
    Boss->TakeHit(1000000.f,false);
    TestTrue(TEXT("Boss death opens a safe collection window before the results screen"),
        F.Mode->bVictoryPending&&F.Mode->Phase==ERoguePhase::Playing);
    const int64 RewardId=F.Mode->VictoryExperienceId;
    TestTrue(TEXT("Boss currency remains a physical sixty-four-obol offering"),F.Mode->Obols&&F.Mode->Obols->GetOutstandingAmount()==64&&F.Mode->RunObols==0);
    TestTrue(TEXT("Exactly one boss crystal remains to be physically collected"),
        RewardId>0&&F.Mode->Expedition->IsExperiencePending(RewardId)&&F.Mode->Expedition->GetExperienceRecordCount()==1);
    TestTrue(TEXT("Living hostile pressure is removed without additional kill rewards"),Hostile->IsActorBeingDestroyed()&&F.Mode->Kills==1);
    TestNull(TEXT("Safe collection cannot spawn new hostiles"),F.Mode->SpawnEnemy(0));
    TestFalse(TEXT("Safe collection cannot reserve another hostile attack"),F.Mode->TryBeginEnemyAttack(Hostile,1.f,true));
    const float HeroHealth=F.Hero->Health;
    F.Hero->ReceiveDamage(100000.f,TEXT("Enemy.Shade.Contact"));
    TestEqual(TEXT("Pending victory is safe from residual incoming damage"),F.Hero->Health,HeroHealth);

    F.Mode->Phase=ERoguePhase::Paused; F.Mode->Tick(10.f);
    TestEqual(TEXT("Paused collection does not consume its three-second window"),F.Mode->VictoryCollectionRemaining,3.f);
    F.Mode->Phase=ERoguePhase::Playing; F.Mode->Tick(3.1f);
    TestTrue(TEXT("Elapsed time alone cannot discard the uncollected boss reward"),F.Mode->bVictoryPending&&F.Mode->Phase==ERoguePhase::Playing);
    TestEqual(TEXT("The encounter timer stops at the actual boss defeat"),F.Mode->RunTime,EndTime);

    ARoguePickup* Crystal=nullptr;
    for (TActorIterator<ARoguePickup> It(F.World);It;++It)
        if (It->ExperienceRecordId==RewardId) { Crystal=*It; break; }
    if (!TestNotNull(TEXT("The existing boss record materializes as an attracted crystal"),Crystal)) return false;
    TestTrue(TEXT("The boss reward uses normal physical magnet travel"),Crystal->IsGloballyAttracted());
    for (int32 I=0;I<50 && F.Mode->Expedition->IsExperiencePending(RewardId);++I) Crystal->Tick(.05f);
    TestFalse(TEXT("Actual crystal arrival consumes its logical reward"),F.Mode->Expedition->IsExperiencePending(RewardId));
    TestEqual(TEXT("One boss crystal produces one collected-shard event"),F.Mode->Expedition->GetCollectedShardCount(),int64(1));
    TestTrue(TEXT("Boss XP uses normal level-up choices before final results"),F.Mode->Phase==ERoguePhase::ChoosingBoon&&F.Mode->bVictoryPending);
    F.Mode->Tick(10.f);
    TestTrue(TEXT("An unresolved gift is never discarded by the victory timer"),F.Mode->Phase==ERoguePhase::ChoosingBoon&&F.Mode->bVictoryPending);
    for (int32 I=0;I<20 && F.Mode->Phase==ERoguePhase::ChoosingBoon;++I) F.Mode->ChooseBoon(0);
    if (!TestTrue(TEXT("All pending normal gift choices can resolve"),F.Mode->Phase==ERoguePhase::Playing)) return false;
    F.Mode->Tick(.01f);
    TestTrue(TEXT("Resolved XP and choices cannot discard uncollected boss currency"),F.Mode->bVictoryPending&&F.Mode->Phase==ERoguePhase::Playing&&F.Mode->RunObols==0);
    ARoguePickup* Coin=nullptr;
    for(TActorIterator<ARoguePickup> It(F.World);It;++It)
        if(It->Kind==ERoguePickupKind::Obol&&!It->IsActorBeingDestroyed()){Coin=*It;break;}
    if(!TestNotNull(TEXT("Boss coin materializes for real collection"),Coin))return false;
    TestTrue(TEXT("Boss currency uses the same physical magnet collection window"),Coin->IsGloballyAttracted()&&Coin->ObolAmount==64);
    for(int32 I=0;I<100&&F.Mode->Obols->GetOutstandingAmount()>0;++I)Coin->Tick(.05f);
    TestEqual(TEXT("Actual coin arrival credits the full reward once"),F.Mode->RunObols,64);
    TestEqual(TEXT("No boss coin remains stranded in the ledger"),F.Mode->Obols->GetOutstandingAmount(),int64(0));
    TestFalse(TEXT("The collected boss coin cannot pay twice"),Coin->TryCollect());
    F.Mode->Tick(.01f);
    TestTrue(TEXT("Resolved rewards finish the run exactly once"),F.Mode->Phase==ERoguePhase::Victory&&!F.Mode->bVictoryPending);
    const int32 Obols=F.Mode->RunObols, Loot=F.Mode->RunLoot.Num();
    Boss->TakeHit(1000000.f,false); F.Mode->Tick(10.f);
    TestEqual(TEXT("Repeated boss callbacks cannot duplicate victory currency"),F.Mode->RunObols,Obols);
    TestEqual(TEXT("Repeated boss callbacks cannot duplicate victory gear"),F.Mode->RunLoot.Num(),Loot);

    F.Mode->StartRun();
    ARogueEnemy* AbandonedBoss=F.Mode->SpawnEnemy(5,&BossPosition);
    if (!AbandonedBoss) return false;
    AbandonedBoss->WardenPhase=3;AbandonedBoss->bWardenPhasePatternComplete=true;
    AbandonedBoss->TakeHit(1000000.f,false);
    F.Mode->EndRun(false); F.Mode->Tick(10.f);
    TestTrue(TEXT("Abandoning a pending collection cannot later switch defeat into victory"),
        F.Mode->Phase==ERoguePhase::Defeat&&!F.Mode->bVictoryPending);
    return true;
}
#endif
