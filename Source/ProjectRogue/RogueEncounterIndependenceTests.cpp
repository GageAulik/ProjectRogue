#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueEnemyFormations.h"
#include "RogueEncounterDirector.h"
#include "RogueArena.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ScopeExit.h"

namespace RogueEncounterIndependenceTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;
    bool Initialize(int32 Seed)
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
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);
        const FString Previous=FCommandLine::Get();FCommandLine::Set(*FString::Printf(TEXT("-RogueRunSeed=%d %s"),Seed,*Previous));
        ON_SCOPE_EXIT {FCommandLine::Set(*Previous);};
        Mode->StartRun();Hero->Camera->SetOrthoWidth(1500.f);Hero->Health=Hero->Stats.MaxHealth=100000.f;
        // This fixture isolates event dependencies on deterministic flat ground.
        // The live delivery fixture separately keeps production streamed terrain.
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        return Mode->Phase==ERoguePhase::Playing&&Mode->RunSeed==Seed&&Mode->PowerScrolls;
    }
    static constexpr float FrameSeconds=1.f/60.f;
    void Step()
    {
        constexpr float Dt=FrameSeconds;Hero->Health=Hero->Stats.MaxHealth=100000.f;
        Mode->Tick(Dt);
        // The hero intentionally does not attack: every earlier encounter must
        // remain alive while subsequent scheduled events arrive on their clock.
        TArray<TWeakObjectPtr<AActor>> Actors;
        for(TActorIterator<AActor> It(World);It;++It)
            if(*It!=Mode&&*It!=Hero&&!It->IsActorBeingDestroyed()&&It->IsActorTickEnabled())Actors.Add(*It);
        for(const auto& Weak:Actors)if(AActor* A=Weak.Get();A&&!A->IsActorBeingDestroyed())A->Tick(Dt);
    }
    void At(float Time){Mode->RunTime=Time-FrameSeconds;Step();}
    template<typename Predicate> bool Until(Predicate Ready,float Seconds=20.f)
    {for(int32 I=0;I<FMath::CeilToInt(Seconds/FrameSeconds)&&!Ready();++I)Step();return Ready();}
    TSet<int32> RingGroups() const
    {
        TSet<int32> Result;TMap<int32,TArray<const ARogueEnemy*>> Groups;
        for(const auto& E:Mode->Enemies)if(IsValid(E)&&!E->bDead&&E->IsIntactShieldRingMember())Groups.FindOrAdd(E->GetFormationSnapshot().GroupId).Add(E);
        for(const auto& Pair:Groups)
        {
            const auto& Members=Pair.Value;const auto First=Members[0]->GetFormationSnapshot();const auto Path=First.TerrainPath;
            if(!Path.IsValid()||Path->Frames.IsEmpty()||Path->RingStarts.Num()!=2||Path->RingCounts.Num()!=2||
                Path->RingStarts[0]!=0||Path->RingStarts[1]!=Path->RingCounts[0]||Path->RingCounts[0]<3||Path->RingCounts[1]<3||
                Path->RingCounts[0]+Path->RingCounts[1]!=Members.Num()||Path->Frames[0].Num()!=Members.Num())continue;
            bool Complete=true;TSet<int32> Slots;
            for(const auto* E:Members)
            {const auto Snapshot=E->GetFormationSnapshot();Slots.Add(Snapshot.Slot);Complete&=Snapshot.TerrainPath==Path&&Snapshot.MemberCount==Members.Num()&&Path->RingForSlot(Snapshot.Slot)>=0;}
            if(Complete&&Slots.Num()==Members.Num())Result.Add(Pair.Key);
        }
        return Result;
    }
    int32 LivingChampions() const
    {int32 Count=0;for(int32 I=0;I<4;++I)if(auto* E=Mode->GetPowerEncounterEnemy(I);IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())++Count;return Count;}
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScheduledEncounterIndependenceTest,"ProjectRogue.Encounters.ScheduledEventsHaveIndependentClocksAndRewardIdentities",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScheduledEncounterIndependenceTest::RunTest(const FString&)
{
    using namespace RogueEncounterIndependenceTests;
    FWorld F;if(!TestTrue(TEXT("Independent schedule fixture owns a seeded live world"),F.Initialize(714)))return false;
    auto* M=F.Mode;auto* Ledger=M->PowerScrolls.Get();TWeakObjectPtr<ARogueEnemy> Champions[4];int64 RewardIds[4];TSet<int64> UniqueRewards;
    for(int32 I=0;I<4;++I){RewardIds[I]=Ledger->GetEncounterRewardId(I);UniqueRewards.Add(RewardIds[I]);}
    TestEqual(TEXT("The four scheduled reward identities are distinct before any encounter"),UniqueRewards.Num(),4);
    const auto Alive=[&](int32 Index){auto* E=M->GetPowerEncounterEnemy(Index);return IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed();};
    F.At(RogueEncounterDirector::PowerEncounterTime(0,900.f));
    TestTrue(TEXT("The first champion arrives on its own clock"),F.Until([&]{return Alive(0);}));Champions[0]=M->GetPowerEncounterEnemy(0);
    F.At(180.f);
    TestTrue(TEXT("The first two-band ring arrives while the first champion remains alive"),F.Until([&]{return F.RingGroups().Num()==1;})&&Alive(0));
    const auto FirstRing=F.RingGroups();
    TestEqual(TEXT("A living scheduled champion never auto-awards its scroll for a ring arrival"),Ledger->GetDefeatedEncounterCount(),0);
    struct FRingMember
    {
        TWeakObjectPtr<ARogueEnemy> Enemy;
        FRogueEnemyFormationSnapshot Original;
    };
    TArray<FRingMember> FirstRingMembers;
    for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())FirstRingMembers.Add({E,E->GetFormationSnapshot()});
    // The authored second cue is six minutes later. Clock jumps must not freeze
    // the first enclosure in its initial offscreen pose throughout that gap.
    // Give its whole approach real production ticks while preserving every
    // living encounter; no shields are broken to make later admission easier.
    const float FirstApproachStart=M->RunTime;const int32 FirstApproachKills=M->Kills;
    for(int32 Step=0;Step<FMath::CeilToInt(60.f/FWorld::FrameSeconds);++Step)F.Step();
    bool PreservedFirstRing=!FirstRingMembers.IsEmpty()&&F.RingGroups().Num()==1;
    for(const auto& Saved:FirstRingMembers)
    {
        const auto* E=Saved.Enemy.Get();
        if(!IsValid(E)||E->bDead||E->IsActorBeingDestroyed()||!E->IsIntactShieldRingMember()){PreservedFirstRing=false;continue;}
        const auto Current=E->GetFormationSnapshot();
        PreservedFirstRing&=Current.GroupId==Saved.Original.GroupId&&Current.Slot==Saved.Original.Slot&&
            Current.MemberCount==Saved.Original.MemberCount&&Current.Anchor.Equals(Saved.Original.Anchor,.01f)&&
            Current.TerrainPath==Saved.Original.TerrainPath&&E->BlocksPlayerMovement();
    }
    TestTrue(TEXT("The first ring receives sixty seconds of ordinary approach without losing any shield, actor, slot or encounter identity"),
        PreservedFirstRing&&Alive(0)&&M->Kills==FirstApproachKills&&Ledger->GetDefeatedEncounterCount()==0&&M->RunTime-FirstApproachStart>=59.9f);
    F.At(300.f);
    TestTrue(TEXT("Asterion arrives at five minutes without the first champion's defeat"),F.Until([&]{return Alive(1);})&&Alive(0));Champions[1]=M->GetPowerEncounterEnemy(1);
    if(auto* Bull=Champions[1].Get())TestEqual(TEXT("The second reward stays bound to the real named miniboss"),Bull->Kind,ARogueEnemy::MinibossKind);
    F.At(RogueEncounterDirector::PowerEncounterTime(2,900.f));
    TestTrue(TEXT("The third champion arrives while Asterion and the first champion are still alive"),F.Until([&]{return Alive(2);})&&Alive(0)&&Alive(1));Champions[2]=M->GetPowerEncounterEnemy(2);
    F.At(540.f);
    TestTrue(TEXT("The second scheduled ring arrives while the first ring and all earlier champions remain alive"),F.Until([&]{return F.RingGroups().Num()>=2;})&&Alive(0)&&Alive(1)&&Alive(2));
    const auto BothRings=F.RingGroups();for(int32 Group:FirstRing)TestTrue(TEXT("The second enclosure preserves the first ring's live identity"),BothRings.Contains(Group));
    TestEqual(TEXT("Exactly two scheduled ring opportunities have been delivered"),M->RingsSpawned,2);
    // Admission alone is insufficient: independently planned ranks must stay
    // separated as both groups execute their own inward motion every frame.
    TArray<FRingMember> RingMembers;
    for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())
        RingMembers.Add({E,E->GetFormationSnapshot()});
    bool StableRings=BothRings.Num()==2&&!RingMembers.IsEmpty(),SeparatedRings=StableRings,ActiveRings=true;
    float MinimumBodyGap=TNumericLimits<float>::Max();int32 CrossGroupChecks=0;
    const float CoexistenceStart=M->RunTime;const int32 CoexistenceSteps=FMath::CeilToInt(30.f/FWorld::FrameSeconds);
    for(int32 Step=0;Step<=CoexistenceSteps;++Step)
    {
        if(Step>0)F.Step();
        for(int32 A=0;A<RingMembers.Num();++A)
        {
            const auto& Saved=RingMembers[A];auto* E=Saved.Enemy.Get();
            if(!IsValid(E)||E->IsActorBeingDestroyed()||!E->IsIntactShieldRingMember())
            {StableRings=false;continue;}
            const auto Current=E->GetFormationSnapshot();
            StableRings&=Current.GroupId==Saved.Original.GroupId&&Current.Slot==Saved.Original.Slot&&
                Current.MemberCount==Saved.Original.MemberCount&&Current.Anchor.Equals(Saved.Original.Anchor,.01f)&&
                Current.SpawnAnchor.Equals(Saved.Original.SpawnAnchor,.01f)&&Current.TerrainPath==Saved.Original.TerrainPath;
            if(Step==CoexistenceSteps)ActiveRings&=Current.Phase==ERogueEnemyFormationPhase::Active&&E->BlocksPlayerMovement();
            for(int32 B=A+1;B<RingMembers.Num();++B)
            {
                auto* Other=RingMembers[B].Enemy.Get();
                if(Saved.Original.GroupId==RingMembers[B].Original.GroupId||!IsValid(Other)||!Other->IsIntactShieldRingMember())continue;
                const float Gap=FVector::Dist2D(E->GetActorLocation(),Other->GetActorLocation())-E->CollisionRadius-Other->CollisionRadius;
                MinimumBodyGap=FMath::Min(MinimumBodyGap,Gap);++CrossGroupChecks;
                SeparatedRings&=Gap>=-.01f;
            }
        }
    }
    TestTrue(TEXT("Both living rings retain every original member, anchor, path, and slot throughout thirty seconds of real ticks"),StableRings&&F.RingGroups().Num()==2);
    TestTrue(TEXT("Intact shield bodies from independent rings never overlap during their concurrent approach"),SeparatedRings&&CrossGroupChecks>0);
    TestTrue(TEXT("Both complete ring groups remain active physical blockers"),ActiveRings);
    TestTrue(TEXT("The coexistence regression advances thirty seconds of the live event clock"),M->RunTime-CoexistenceStart>=29.9f);
    AddInfo(FString::Printf(TEXT("Concurrent ring approach: members=%d seconds=%.1f cross_group_checks=%d minimum_body_gap=%.3f stable=%d active=%d"),
        RingMembers.Num(),M->RunTime-CoexistenceStart,CrossGroupChecks,MinimumBodyGap,StableRings?1:0,ActiveRings?1:0));
    F.At(RogueEncounterDirector::PowerEncounterTime(3,900.f));
    TestTrue(TEXT("The fourth champion arrives on its own authored clock while all earlier champions remain alive"),F.Until([&]{return F.LivingChampions()==4;}));Champions[3]=M->GetPowerEncounterEnemy(3);
    F.At(780.f);
    TestEqual(TEXT("All four designated champions coexist into the late run without earlier reward completion"),F.LivingChampions(),4);
    TestEqual(TEXT("All four uncompleted opportunities remain unearned before the final encounter"),Ledger->GetDefeatedEncounterCount(),0);
    F.At(900.f);
    TestTrue(TEXT("The Warden arrives on the final encounter's clock while all four earlier champions are alive"),F.Until([&]{return IsValid(M->Boss)&&!M->Boss->bDead;})&&F.LivingChampions()==4);
    for(int32 I=0;I<4;++I)
    {
        auto* E=Champions[I].Get();
        TestTrue(*FString::Printf(TEXT("Warden arrival preserves champion%d's actor and unchanged reward identity"),I),IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed()&&M->GetPowerEncounterEnemy(I)==E&&Ledger->GetEncounterRewardId(I)==RewardIds[I]);
    }
    TestFalse(TEXT("Unfinished earlier rewards cannot auto-end a run at final arrival"),M->bVictoryPending);
    const int32 ChampionsAliveAtWarden=F.LivingChampions();
    bool BullWarning=false,WardenWarning=false;
    const float AttackWindowStart=M->RunTime;int32 BullVisibleFrames=0,BullReadyVisibleFrames=0;
    float BullMinimumDistance=MAX_flt,BullMaximumDistance=0.f;
    for(int32 Step=0;Step<FMath::CeilToInt(45.f/FWorld::FrameSeconds)&&!(BullWarning&&WardenWarning);++Step)
    {
        F.Step();
        if(auto* Bull=Champions[1].Get();IsValid(Bull)&&!Bull->bDead)
        {
            const bool Visible=F.Hero->IsPointInCombatView(Bull->GetActorLocation(),35.f);
            BullVisibleFrames+=Visible?1:0;BullReadyVisibleFrames+=Visible&&Bull->GetMinibossRecoveryRemaining()<=0.f?1:0;
            const float Distance=FVector::Dist2D(Bull->GetActorLocation(),F.Hero->GetActorLocation());
            BullMinimumDistance=FMath::Min(BullMinimumDistance,Distance);BullMaximumDistance=FMath::Max(BullMaximumDistance,Distance);
            BullWarning|=Bull->GetMinibossRecoveryRemaining()<=0.f&&Bull->TelegraphRemaining>0.f;
        }
        if(IsValid(M->Boss)&&!M->Boss->bDead)
            WardenWarning|=M->Boss->GetWardenRecoveryRemaining()<=0.f&&M->Boss->TelegraphRemaining>0.f;
    }
    AddInfo(FString::Printf(TEXT("Concurrent boss warnings: seconds=%.2f Asterion_visible_frames=%d ready_visible_frames=%d distance_min/max=%.2f/%.2f Asterion_warning=%d Warden_warning=%d"),
        M->RunTime-AttackWindowStart,BullVisibleFrames,BullReadyVisibleFrames,BullMinimumDistance,BullMaximumDistance,BullWarning?1:0,WardenWarning?1:0));
    TestTrue(TEXT("Living Asterion can start a real warned attack after the Warden arrives"),BullWarning);
    TestTrue(TEXT("The Warden can start a real warned attack while earlier champions remain alive"),WardenWarning&&F.LivingChampions()==4);
    // Shared warning spacing still applies even though encounter lifetimes are
    // independent. Reserve one fresh slot, then reject another same-frame claim.
    M->RunTime+=10.f;
    TestTrue(TEXT("The shared warning check uses two distinct living champions"),Alive(0)&&Alive(2)&&Champions[0]!=Champions[2]);
    TestTrue(TEXT("A living earlier champion can claim a later shared warning slot"),M->TryBeginEnemyAttack(Champions[0].Get(),.7f,true));
    TestFalse(TEXT("Another living champion cannot bypass the shared simultaneous-warning limit"),M->TryBeginEnemyAttack(Champions[2].Get(),.7f,true));
    for(int32 I=3;I>=0;--I)if(auto* E=Champions[I].Get();IsValid(E)&&!E->bDead)
    {
        E->TakeHit(1000000.f,false,0.f,false,TEXT("Weapon.Spear"));
        TestTrue(*FString::Printf(TEXT("Champion%d still awards its own scroll when killed after the Warden arrives"),I),E->bDead&&Ledger->IsEncounterDefeated(I)&&Ledger->GetEncounterRewardId(I)==RewardIds[I]);
        E->TakeHit(1000000.f,false,0.f,false,TEXT("Weapon.Spear"));
        Ledger->AwardEncounterReward(I,E->GetActorLocation());
    }
    TestEqual(TEXT("Only the four actual designated deaths earn four scroll rewards"),Ledger->GetDefeatedEncounterCount(),4);
    TestEqual(TEXT("Repeated callbacks never add a seventh reward identity"),Ledger->GetRecordCount(),6);
    TestEqual(TEXT("Killing champions does not automatically collect their scrolls"),Ledger->GetCollectedCount(),0);
    TestTrue(TEXT("The Warden remains alive while previous rewards are earned"),IsValid(M->Boss)&&!M->Boss->bDead&&M->Phase==ERoguePhase::Playing);
    AddInfo(FString::Printf(TEXT("Independent timeline: time=%.1f rings=%d attempts=%d final_reason=%s champions_alive_after_warden=%d rewards_after_actual_kills=%d total_population=%d"),
        M->RunTime,M->RingsSpawned,M->RingAttempts,*M->RingLastReason.ToString(),ChampionsAliveAtWarden,Ledger->GetDefeatedEncounterCount(),M->Enemies.Num()));

    FWorld Late;if(!TestTrue(TEXT("Late-dispatch fixture owns a fresh run"),Late.Initialize(170218)))return false;
    Late.At(780.f);
    TestTrue(TEXT("Missing all earlier dispatch times cannot serialize the four independent champion arrivals"),Late.Until([&]{return Late.LivingChampions()==4;},30.f));
    TestTrue(TEXT("Both missed ring cues remain separate opportunities despite earlier living champions"),Late.Until([&]{return Late.RingGroups().Num()>=2;},30.f));
    TestEqual(TEXT("Late arrival grants no unearned scroll rewards"),Late.Mode->PowerScrolls->GetDefeatedEncounterCount(),0);
    Late.At(900.f);
    TestTrue(TEXT("The final clock remains independent in the late-dispatch case"),Late.Until([&]{return IsValid(Late.Mode->Boss)&&!Late.Mode->Boss->bDead;})&&Late.LivingChampions()==4);
    AddInfo(FString::Printf(TEXT("Late independent timeline: time=%.1f living_champions=%d rings=%d attempts=%d final_reason=%s warden=%d"),Late.Mode->RunTime,
        Late.LivingChampions(),Late.Mode->RingsSpawned,Late.Mode->RingAttempts,*Late.Mode->RingLastReason.ToString(),IsValid(Late.Mode->Boss)?1:0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueScheduledChampionRetryTest,"ProjectRogue.Encounters.MissingChampionRetryPreservesEscortsAndLaterSchedules",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueScheduledChampionRetryTest::RunTest(const FString&)
{
    using namespace RogueEncounterIndependenceTests;
    FWorld F;if(!TestTrue(TEXT("Single-actor retry fixture owns a seeded live world"),F.Initialize(131071)))return false;
    auto* M=F.Mode;auto* Ledger=M->PowerScrolls.Get();int64 RewardIds[4];
    for(int32 I=0;I<4;++I)RewardIds[I]=Ledger->GetEncounterRewardId(I);
    F.At(90.f);
    if(!TestTrue(TEXT("The original designated champion is delivered"),F.Until([&]{return IsValid(M->GetPowerEncounterEnemy(0));})))return false;
    const int32 OriginalAllocation=M->GetScheduledEncounterPopulationCount(true);
    TestTrue(TEXT("The original designated formation includes real surviving escorts"),OriginalAllocation>1);
    TArray<TWeakObjectPtr<ARogueEnemy>> OriginalSurvivors;
    for(const auto& E:M->Enemies)if(IsValid(E)&&E!=M->GetPowerEncounterEnemy(0))OriginalSurvivors.Add(E);
    for(int32 Replacement=0;Replacement<3;++Replacement)
    {
        auto* Lost=M->GetPowerEncounterEnemy(0);const int32 Kills=M->Kills;
        Lost->Destroy(); // Deliberately remove only the bound leader, never its escort.
        F.At(M->RunTime+1.2f);
        if(!TestTrue(TEXT("The same reward receives one replacement champion"),F.Until([&]{auto* E=M->GetPowerEncounterEnemy(0);return IsValid(E)&&E!=Lost&&!E->IsActorBeingDestroyed();})))return false;
        TestEqual(TEXT("A leader-only retry cannot accumulate duplicate scheduled escorts"),M->GetScheduledEncounterPopulationCount(true),OriginalAllocation);
        bool Preserved=true;
        for(const auto& Weak:OriginalSurvivors)
        {auto* E=Weak.Get();Preserved&=IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed()&&M->Enemies.Contains(E);}
        TestTrue(TEXT("Every original escort and unrelated actor survives each missing-leader retry"),Preserved);
        TestTrue(TEXT("Replacing a missing actor earns no kill or reward and preserves its saved identity"),M->Kills==Kills&&Ledger->GetDefeatedEncounterCount()==0&&Ledger->GetEncounterRewardId(0)==RewardIds[0]);
    }
    F.At(900.f);
    TestTrue(TEXT("Three missing-leader retries cannot exhaust later champions' or Warden's scheduled allocation"),F.Until([&]{return F.LivingChampions()==4&&IsValid(M->Boss)&&!M->Boss->bDead;},30.f));
    TestTrue(TEXT("The complete surviving major schedule stays inside its bounded allocation"),M->GetScheduledEncounterPopulationCount(true)<=32&&M->Enemies.Num()<=M->GetTotalEnemyPopulationLimit());
    for(int32 I=0;I<4;++I)
    {
        TestEqual(TEXT("Later arrivals preserve all four original scroll identities"),Ledger->GetEncounterRewardId(I),RewardIds[I]);
        if(auto* E=M->GetPowerEncounterEnemy(I);IsValid(E))
        {E->TakeHit(1000000.f,false,0.f,false,TEXT("Weapon.Spear"));TestTrue(TEXT("Every retried or original champion still earns exactly its own reward"),Ledger->IsEncounterDefeated(I));}
    }
    TestEqual(TEXT("Missing actors never create extra logical rewards"),Ledger->GetRecordCount(),6);
    TestEqual(TEXT("Only the four actual final champion deaths earn power rewards"),Ledger->GetDefeatedEncounterCount(),4);
    TestEqual(TEXT("No replacement automatically collects a scroll"),Ledger->GetCollectedCount(),0);
    AddInfo(FString::Printf(TEXT("Single-leader retry: replacements=3 initial_major_allocation=%d original_survivors=%d final_major_allocation=%d warden=%d earned_rewards=%d"),
        OriginalAllocation,OriginalSurvivors.Num(),M->GetScheduledEncounterPopulationCount(true),IsValid(M->Boss)?1:0,Ledger->GetDefeatedEncounterCount()));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueHoundArrivalOutsideLivingRingTest,"ProjectRogue.Encounters.HoundChampionArrivesOutsideStationaryShieldRing",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueHoundArrivalOutsideLivingRingTest::RunTest(const FString&)
{
    using namespace RogueEncounterIndependenceTests;
    FWorld F;if(!TestTrue(TEXT("Hound radius regression owns a seeded flat world"),F.Initialize(714)))return false;
    auto* M=F.Mode;auto* Ledger=M->PowerScrolls.Get();
    F.Hero->SetActorLocation(FVector::ZeroVector);F.Hero->Camera->SetOrthoWidth(1500.f);M->RunTime=180.f;
    const int64 RewardId=Ledger->GetEncounterRewardId(3);
    // Preserve the exact historical deadlock geometry independently of the
    // production planner's evolving candidate order. These are real actors,
    // with their original two immutable ranks, full bodies and live shields.
    auto HistoricalPath=MakeShared<FRogueShieldRingPath>();
    HistoricalPath->RingStarts={0,72};HistoricalPath->RingCounts={72,78};
    HistoricalPath->NominalRadii.Add(FVector2D(1137.36f,1241.36f));
    TArray<FVector> HistoricalPositions;
    for(int32 Band=0;Band<2;++Band)for(int32 Slot=0;Slot<HistoricalPath->RingCounts[Band];++Slot)
    {
        const float Radius=Band==0?1137.36f:1241.36f;
        const float Angle=(float(Slot)+(Band==0?0.f:.5f))*2.f*PI/HistoricalPath->RingCounts[Band];
        HistoricalPositions.Add(FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Radius);
    }
    HistoricalPath->Frames.Add(HistoricalPositions);
    const int32 RingCount=HistoricalPositions.Num();
    for(int32 Slot=0;Slot<RingCount;++Slot)
    {
        auto* E=M->SpawnEnemy(ARogueEnemy::ShieldSkeletonKind,&HistoricalPositions[Slot]);
        if(!TestNotNull(TEXT("Historical blocker fixture creates each real shield actor"),E))return false;
        E->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,FVector::ZeroVector,FVector::ForwardVector,Slot,RingCount,
            HistoricalPositions[Slot].Size2D(),1.f,0.f,194001);
        E->SetTerrainRingPath(HistoricalPath);
    }
    if(!TestTrue(TEXT("The exact historical deadlock retains all 150 offscreen shields in one two-rank enclosure"),RingCount==150&&F.RingGroups().Num()==1))return false;
    struct FSavedRingMember
    {
        TWeakObjectPtr<ARogueEnemy> Enemy;
        FVector Position;
        FRogueEnemyFormationSnapshot Formation;
    };
    TArray<FSavedRingMember> RingMembers;
    for(ARogueEnemy* E:M->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())
        RingMembers.Add({E,E->GetActorLocation(),E->GetFormationSnapshot()});
    if(!TestEqual(TEXT("Every admitted ring slot has its original living actor"),RingMembers.Num(),RingCount))return false;
    const auto Path=RingMembers[0].Formation.TerrainPath;
    if(!TestTrue(TEXT("The historical enclosure retains both immutable offscreen ranks"),Path.IsValid()&&Path->RingStarts.Num()==2&&Path->RingCounts.Num()==2))return false;
    bool WholeRingOffscreen=true,UniformRadii=true;
    const float Width=F.Hero->Camera->OrthoWidth,Aspect=RogueEnemyFormations::ViewAspect(M);
    float Radii[2]={0.f,0.f};
    for(int32 Band=0;Band<2;++Band)
        Radii[Band]=Path->Frames[0][Path->RingStarts[Band]].Size2D();
    for(const auto& Saved:RingMembers)
    {
        WholeRingOffscreen&=RogueEnemyFormations::RingFootprintOutsideView(Saved.Position-F.Hero->GetActorLocation(),Width,Aspect);
        const int32 Band=Path->RingForSlot(Saved.Formation.Slot);
        UniformRadii&=Band>=0&&FMath::IsNearlyEqual(FVector::Dist2D(Saved.Position,Saved.Formation.Anchor),Radii[Band],.05f);
    }
    TestTrue(TEXT("The entire stationary ring is initially off-screen with uniform uncontracted radii"),WholeRingOffscreen&&UniformRadii);
    constexpr int32 HoundChampionKind=10;
    if(!TestTrue(TEXT("The production Hound champion has its authored body specification"),M->EnemyArchetypes.IsValidIndex(HoundChampionKind)))return false;
    const float HoundRadius=M->EnemyArchetypes[HoundChampionKind].Radius;
    const float RequiredClearance=HoundRadius+RingMembers[0].Enemy->CollisionRadius+8.f;
    const float PreferredDistance=FMath::Max(800.f,Width*.78f);
    float PreferredClearance[2]={TNumericLimits<float>::Max(),TNumericLimits<float>::Max()};
    for(int32 Candidate=0;Candidate<2;++Candidate)
    {
        const float Distance=PreferredDistance+100.f*Candidate;
        for(int32 Band=0;Band<2;++Band)
        {
            // At the midpoint of a uniformly spaced rank's widest angular gap,
            // this is the greatest possible distance to its nearest blocker.
            const float MaximumNearest=FMath::Sqrt(FMath::Square(Distance)+FMath::Square(Radii[Band])-
                2.f*Distance*Radii[Band]*FMath::Cos(PI/Path->RingCounts[Band]));
            PreferredClearance[Candidate]=FMath::Min(PreferredClearance[Candidate],MaximumNearest);
        }
        TestTrue(*FString::Printf(TEXT("Preferred Hound arrival radius %.0f is blocked at every angle by the stationary enclosure"),Distance),
            UniformRadii&&PreferredClearance[Candidate]+.05f<RequiredClearance);
    }
    // Deliberately do not tick either the director or ring actors: contraction,
    // incidental kills, and other event arrivals cannot open this fixture up.
    M->RunTime=RogueEncounterDirector::PowerEncounterTime(3,900.f);
    const int32 KillsBefore=M->Kills;
    const int32 Arrived=M->SpawnEncounterFormation(ERogueEncounterFormation::HoundPursuit,3);
    auto* Champion=M->GetPowerEncounterEnemy(3);
    if(!TestTrue(TEXT("The designated Hound champion arrives despite both preferred radii being blocked"),
        Arrived>0&&IsValid(Champion)&&!Champion->bDead&&!Champion->IsActorBeingDestroyed()&&Champion->Kind==HoundChampionKind))return false;
    bool Preserved=true,Clear=true;float MinimumArrivalGap=TNumericLimits<float>::Max();
    TSet<const ARogueEnemy*> OriginalActors;
    for(const auto& Saved:RingMembers)
    {
        auto* E=Saved.Enemy.Get();OriginalActors.Add(E);
        if(!IsValid(E)||E->bDead||E->IsActorBeingDestroyed()||!E->IsIntactShieldRingMember()){Preserved=false;continue;}
        const auto Current=E->GetFormationSnapshot();
        Preserved&=M->Enemies.Contains(E)&&E->GetActorLocation().Equals(Saved.Position,.001f)&&
            Current.GroupId==Saved.Formation.GroupId&&Current.Slot==Saved.Formation.Slot&&
            Current.Anchor.Equals(Saved.Formation.Anchor,.001f)&&Current.TerrainPath==Saved.Formation.TerrainPath&&
            Current.Age==Saved.Formation.Age&&Current.TerrainPathAge==Saved.Formation.TerrainPathAge;
    }
    for(const ARogueEnemy* E:M->Enemies)if(IsValid(E)&&!OriginalActors.Contains(E))
    {
        const FVector Position=E->GetActorLocation();
        Clear&=ARogueArena::IsPositionClear(Position,E->CollisionRadius+6.f,M)&&
            ARogueArena::IsWaterPathClear(Position,Position,E->CollisionRadius,M);
        for(const ARogueEnemy* Other:M->Enemies)if(IsValid(Other)&&Other!=E&&!Other->bDead)
        {
            const float Gap=FVector::Dist2D(Position,Other->GetActorLocation())-E->CollisionRadius-Other->CollisionRadius;
            MinimumArrivalGap=FMath::Min(MinimumArrivalGap,Gap);Clear&=Gap>=7.99f;
        }
    }
    TestTrue(TEXT("Hound admission preserves every ring actor, position, slot, anchor, and motion age"),Preserved&&F.RingGroups().Num()==1);
    TestTrue(TEXT("The Hound and its admitted escorts occupy clear ground with full enemy body clearance"),Clear);
    TestEqual(TEXT("The fourth opportunity retains its original reward identity"),Ledger->GetEncounterRewardId(3),RewardId);
    TestTrue(TEXT("Arrival earns no kill, power scroll, or automatic collection"),M->Kills==KillsBefore&&Ledger->GetDefeatedEncounterCount()==0&&
        Ledger->GetCollectedCount()==0&&!Ledger->IsAvailable(RewardId)&&!Ledger->IsConsumed(RewardId));
    const int32 Population=M->Enemies.Num();
    TestEqual(TEXT("A repeated dispatch cannot duplicate the living Hound formation"),M->SpawnEncounterFormation(ERogueEncounterFormation::HoundPursuit,3),0);
    TestTrue(TEXT("A repeated dispatch preserves its champion and exactly six logical rewards"),M->Enemies.Num()==Population&&
        M->GetPowerEncounterEnemy(3)==Champion&&Ledger->GetRecordCount()==6&&Ledger->GetEncounterRewardId(3)==RewardId);
    AddInfo(FString::Printf(TEXT("Static-ring Hound arrival: members=%d radii=%.2f/%.2f body=%.1f required_clearance=%.1f preferred_max_clearance=%.2f/%.2f champion_distance=%.2f arrived=%d minimum_body_gap=%.3f"),
        RingCount,Radii[0],Radii[1],HoundRadius,RequiredClearance,PreferredClearance[0],PreferredClearance[1],
        FVector::Dist2D(Champion->GetActorLocation(),F.Hero->GetActorLocation()),Arrived,MinimumArrivalGap));
    return true;
}
#endif
