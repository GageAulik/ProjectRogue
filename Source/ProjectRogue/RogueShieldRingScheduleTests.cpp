#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueEncounterDirector.h"
#include "RogueRingValidationGeometry.h"
#include "RogueEnemyFormations.h"
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueShieldRingScheduleTests
{
struct FWorld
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
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        return true;
    }
    void Clear()
    {const auto Enemies=Mode->Enemies;for(ARogueEnemy* E:Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();Mode->InvalidateEnemySeparation();}
    int32 RingCount() const
    {int32 Count=0;for(const ARogueEnemy* E:Mode->Enemies)if(IsValid(E)&&!E->bDead&&E->IsIntactShieldRingMember())++Count;return Count;}
    TSet<int32> RingGroups() const
    {TSet<int32> Groups;for(const auto& E:Mode->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())Groups.Add(E->GetFormationSnapshot().GroupId);return Groups;}
    bool HasCompleteRing(int32 ReservedSlots,int32 Group=INDEX_NONE,bool IncludeSoftBodies=false) const
    {
        TArray<const ARogueEnemy*> Ring;
        for(const ARogueEnemy* E:Mode->Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())
        {if(Group==INDEX_NONE)Group=E->GetFormationSnapshot().GroupId;if(E->GetFormationSnapshot().GroupId==Group)Ring.Add(E);}
        if(Ring.IsEmpty()||Ring.Num()>ReservedSlots){UE_LOG(LogTemp,Display,TEXT("Scheduler geometry failure: group=%d count=%d reserved=%d"),Group,Ring.Num(),ReservedSlots);return false;}
        Ring.Sort([](const ARogueEnemy& A,const ARogueEnemy& B){return A.GetFormationSnapshot().Slot<B.GetFormationSnapshot().Slot;});
        const auto First=Ring[0]->GetFormationSnapshot();const auto Path=First.TerrainPath;
        if(!Path.IsValid()||Path->RingStarts.Num()!=2||Path->RingCounts.Num()!=2||Path->NominalRadii.IsEmpty()||Path->Frames.IsEmpty()||
            Path->RingStarts[0]!=0||Path->RingStarts[1]!=Path->RingCounts[0]||Path->RingCounts[0]<3||Path->RingCounts[1]<3||
            Path->RingCounts[0]+Path->RingCounts[1]!=Ring.Num()||Path->Frames[0].Num()!=Ring.Num())
        {UE_LOG(LogTemp,Display,TEXT("Scheduler geometry failure: incomplete topology group=%d members=%d"),Group,Ring.Num());return false;}
        if(Path->SecondsPerFrame<=0.f)return false;
        const float Frame=FMath::Clamp(First.TerrainPathAge/Path->SecondsPerFrame,0.f,float(Path->Frames.Num()-1));
        const int32 FrameA=FMath::FloorToInt(Frame),FrameB=FMath::Min(FrameA+1,Path->Frames.Num()-1);
        TArray<FVector> CurrentPoints;CurrentPoints.Reserve(Ring.Num());
        for(int32 Slot=0;Slot<Ring.Num();++Slot)CurrentPoints.Add(FMath::Lerp(Path->Frames[FrameA][Slot],Path->Frames[FrameB][Slot],Frame-FrameA));
        FVector2D Radii=FVector2D::ZeroVector;
        for(int32 Band=0;Band<2;++Band)
        {
            float Low=MAX_flt,High=0.f;
            for(int32 Slot=Path->RingStarts[Band];Slot<Path->RingStarts[Band]+Path->RingCounts[Band];++Slot)
            {const float Radius=CurrentPoints[Slot].Size2D();Low=FMath::Min(Low,Radius);High=FMath::Max(High,Radius);}
            (Band==0?Radii.X:Radii.Y)=(Low+High)*.5f;
        }
        if(Radii.X<=0.||Radii.Y<=Radii.X)return false;
        for(int32 Slot=0;Slot<Ring.Num();++Slot)
        {
            const auto F=Ring[Slot]->GetFormationSnapshot();const int32 Band=Path->RingForSlot(Slot),Next=Path->NextSlot(Slot);
            if(Band<0||Band>=2||!Ring.IsValidIndex(Next)||F.Slot!=Slot||F.MemberCount!=Ring.Num()||F.TerrainPath!=Path||!F.Anchor.Equals(First.Anchor)||!FMath::IsNearlyEqual(F.TerrainPathAge,First.TerrainPathAge,.01f))
            {UE_LOG(LogTemp,Display,TEXT("Scheduler geometry failure: metadata group=%d slot=%d actual_slot=%d band=%d next=%d age=%.6f first_age=%.6f same_path=%d"),Group,Slot,F.Slot,Band,Next,F.TerrainPathAge,First.TerrainPathAge,F.TerrainPath==Path);return false;}
            const float Radius=Band==0?float(Radii.X):float(Radii.Y);
            // Check the moving enclosure's accepted geometry itself. Ordinary
            // actors use soft separation; solid shield bodies retain clearance.
            if(FMath::Abs(FVector::Dist2D(Ring[Slot]->GetActorLocation(),F.Anchor)-Radius)>FMath::Min(144.f,Radius*.12f)+.1f||
                !Ring[Slot]->GetActorLocation().Equals(F.Anchor+CurrentPoints[Slot],.1f)||Path->RingForSlot(Next)!=Band||
                !ARogueArena::IsPositionClear(Ring[Slot]->GetActorLocation(),Ring[Slot]->CollisionRadius,Mode)||
                FVector::Dist2D(Path->Frames[0][Slot],Path->Frames[0][Next])>84.1f||
                !RogueRingValidation::ClosedLink(Mode,Ring[Slot]->GetActorLocation(),Ring[Next]->GetActorLocation(),Ring[Slot]->CollisionRadius))
            {
                UE_LOG(LogTemp,Display,TEXT("Scheduler geometry failure: shape group=%d slot=%d age=%.6f frame=%.6f position_delta=%.6f radius_delta=%.6f tolerance=%.6f initial_link=%.6f current_link=%.6f ground=%d closed=%d"),
                    Group,Slot,F.TerrainPathAge,Frame,FVector::Dist2D(Ring[Slot]->GetActorLocation(),F.Anchor+CurrentPoints[Slot]),
                    FMath::Abs(FVector::Dist2D(Ring[Slot]->GetActorLocation(),F.Anchor)-Radius),FMath::Min(144.f,Radius*.12f)+.1f,
                    FVector::Dist2D(Path->Frames[0][Slot],Path->Frames[0][Next]),FVector::Dist2D(Ring[Slot]->GetActorLocation(),Ring[Next]->GetActorLocation()),
                    ARogueArena::IsPositionClear(Ring[Slot]->GetActorLocation(),Ring[Slot]->CollisionRadius,Mode),
                    RogueRingValidation::ClosedLink(Mode,Ring[Slot]->GetActorLocation(),Ring[Next]->GetActorLocation(),Ring[Slot]->CollisionRadius));return false;
            }
            for(int32 Other=Slot+1;Other<Ring.Num();++Other)
                if(FVector::Dist2D(Ring[Slot]->GetActorLocation(),Ring[Other]->GetActorLocation())<Ring[Slot]->CollisionRadius+Ring[Other]->CollisionRadius+1.9f)
                {UE_LOG(LogTemp,Display,TEXT("Scheduler geometry failure: own-body group=%d slots=%d/%d distance=%.6f required=%.6f age=%.6f"),Group,Slot,Other,
                    FVector::Dist2D(Ring[Slot]->GetActorLocation(),Ring[Other]->GetActorLocation()),Ring[Slot]->CollisionRadius+Ring[Other]->CollisionRadius+1.9f,F.TerrainPathAge);return false;}
            for(const ARogueEnemy* Other:Mode->Enemies)
                if(IsValid(Other)&&!Other->bDead&&!Other->IsActorBeingDestroyed()&&!Ring.Contains(Other)&&
                    (IncludeSoftBodies||Other->BlocksPlayerMovement())&&
                    FVector::Dist2D(Ring[Slot]->GetActorLocation(),Other->GetActorLocation())<Ring[Slot]->CollisionRadius+Other->CollisionRadius+1.9f)
                {UE_LOG(LogTemp,Display,TEXT("Scheduler geometry failure: external-body group=%d slot=%d other=%s kind=%d role=%d other_group=%d is_ring=%d blocks=%d distance=%.6f required=%.6f age=%.6f"),
                    Group,Slot,*Other->GetName(),Other->Kind,int32(Other->GetFormationSnapshot().Role),Other->GetFormationSnapshot().GroupId,Other->IsIntactShieldRingMember(),Other->BlocksPlayerMovement(),
                    FVector::Dist2D(Ring[Slot]->GetActorLocation(),Other->GetActorLocation()),Ring[Slot]->CollisionRadius+Other->CollisionRadius+1.9f,F.TerrainPathAge);return false;}
        }
        // The outer rank must enclose the inner rank along both its vertices and
        // edge midpoints; a nominal radius alone cannot prove two nested rings.
        const auto Cross=[](FVector A,FVector B){return A.X*B.Y-A.Y*B.X;};
        for(int32 Outer=Path->RingStarts[1];Outer<Ring.Num();++Outer)for(float Blend:{0.f,.5f})
        {
            const FVector P=FMath::Lerp(Ring[Outer]->GetActorLocation(),Ring[Path->NextSlot(Outer)]->GetActorLocation(),Blend)-First.Anchor;
            const FVector Ray=P.GetSafeNormal2D();double InnerRadius=0.;
            for(int32 Inner=0;Inner<Path->RingCounts[0];++Inner)
            {
                const FVector A=Ring[Inner]->GetActorLocation()-First.Anchor;
                const FVector Edge=Ring[Path->NextSlot(Inner)]->GetActorLocation()-Ring[Inner]->GetActorLocation();
                const double Denominator=Cross(Ray,Edge);if(FMath::Abs(Denominator)<.00001)continue;
                const double Distance=Cross(A,Edge)/Denominator,Along=Cross(A,Ray)/Denominator;
                if(Distance>0.&&Along>=0.&&Along<=1.)InnerRadius=FMath::Max(InnerRadius,Distance);
            }
            if(InnerRadius<=0.||P.Size2D()<=InnerRadius+.1)
            {UE_LOG(LogTemp,Display,TEXT("Scheduler geometry failure: nesting group=%d outer_slot=%d blend=%.2f inner=%.6f outer=%.6f"),Group,Outer,Blend,InnerRadius,P.Size2D());return false;}
        }
        return true;
    }
    bool HasCompleteRings(int32 ExpectedGroups,int32 ReservedSlots,bool IncludeSoftBodies=false) const
    {const auto Groups=RingGroups();if(Groups.Num()!=ExpectedGroups)return false;for(int32 Group:Groups)if(!HasCompleteRing(ReservedSlots,Group,IncludeSoftBodies))return false;return RingCount()<=720;}
    FString DescribeSoftContacts() const
    {
        int32 Count=0;FString First;
        for(const ARogueEnemy* Ring:Mode->Enemies)if(IsValid(Ring)&&Ring->IsIntactShieldRingMember())
            for(const ARogueEnemy* Other:Mode->Enemies)if(IsValid(Other)&&!Other->bDead&&!Other->IsActorBeingDestroyed()&&!Other->BlocksPlayerMovement())
            {
                const float Distance=FVector::Dist2D(Ring->GetActorLocation(),Other->GetActorLocation());
                const float Required=Ring->CollisionRadius+Other->CollisionRadius+1.9f;
                if(Distance>=Required)continue;
                if(Count++==0)First=FString::Printf(TEXT("ring_group=%d slot=%d soft_actor=%s kind=%d distance=%.3f old_required=%.3f blocks=%d"),
                    Ring->GetFormationSnapshot().GroupId,Ring->GetFormationSnapshot().Slot,*Other->GetName(),Other->Kind,Distance,Required,Other->BlocksPlayerMovement()?1:0);
            }
        return FString::Printf(TEXT("soft_contacts=%d first={%s}"),Count,*First);
    }
    ~FWorld(){if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueShieldRingScheduleTest,"ProjectRogue.Encounters.ShieldRingSchedulerPreservesDeferredOpportunities",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueShieldRingScheduleTest::RunTest(const FString&)
{
    RogueShieldRingScheduleTests::FWorld F;if(!TestTrue(TEXT("Isolated scheduler world"),F.Initialize()))return false;
    auto* M=F.Mode;auto* Hero=F.Hero;
    const auto Reset=[&](int32 Seed=131071,float Density=1.f,float Frequency=1.f,float Duration=900.f)
    {
        M->Phase=ERoguePhase::Preparation;M->RunDuration=Duration;M->StartRun();
        M->RunSeed=Seed;M->EncounterRandom.Initialize(Seed^0x51A7D39);
        M->RunDifficulty.OrdinarySpawnRateMultiplier=Density;M->RunDifficulty.EliteFrequencyMultiplier=Frequency;
        M->bPowerEncounterScheduleActive=false;M->bMinibossEncounterStarted=true;
        M->NextEliteTime=10000.f;M->SpawnCountdown=10000.f;M->MaximumEnemies=360;
        Hero->SetActorLocation(FVector::ZeroVector);Hero->Camera->SetOrthoWidth(1500.f);
    };
    const auto StepSchedule=[&](float Delta)
    {
        M->RunTime+=Delta;
        // Each formation shares one atomic movement update. Tick one real
        // member of every existing group, preserving the deliberately frozen
        // ordinary population used by the separate capacity assertions.
        TSet<int32> Advanced;
        const auto Enemies=M->Enemies;
        for(ARogueEnemy* E:Enemies)if(IsValid(E)&&E->IsIntactShieldRingMember())
        {
            const int32 Group=E->GetFormationSnapshot().GroupId;
            if(!Advanced.Contains(Group)){Advanced.Add(Group);E->Tick(Delta);}
        }
        M->TickEncounterDirector(Delta);
    };
    const auto At=[&](float Time,bool WaitForDue=true)
    {
        constexpr float FrameSeconds=1.f/60.f;
        // Clock jumps must not freeze a living first enclosure at its initial
        // offscreen radius throughout the authored gap before the second cue.
        if(F.RingCount()>0&&Time>M->RunTime)
        {
            const float ApproachUntil=FMath::Min(Time,M->RunTime+60.f);
            while(M->RunTime+FrameSeconds<ApproachUntil)StepSchedule(FrameSeconds);
        }
        M->RunTime=FMath::Max(M->RunTime,Time);M->TickEncounterDirector(0.f);
        const int32 Due=(Time>=M->RunDuration*.2f?1:0)+(Time>=M->RunDuration*.6f?1:0);
        // A cheap rejected first candidate still owns a due opportunity. Retry
        // it through real director slices instead of requiring an already
        // pending job. A first-cue assertion never advances into the second cue.
        const float Deadline=FMath::Min(M->RunTime+20.f,Due==1?M->RunDuration*.6f-.001f:MAX_flt);
        for(int32 Frame=0;WaitForDue&&Frame<1200&&M->RunTime+FrameSeconds<=Deadline;++Frame)
        {
            const int32 Delivered=(M->ShieldRingDelivered[0]?1:0)+(M->ShieldRingDelivered[1]?1:0);
            if(Delivered>=Due)break;
            StepSchedule(FrameSeconds);
        }
    };
    const int32 ReservedSlots=RogueEnemyFormations::RingReservationCount(1500.f,30.f);
    TestTrue(TEXT("Both circular bands fit the ordinary default enemy budget"),ReservedSlots>RogueEnemyFormations::RingMemberCount(1500.f,30.f)&&ReservedSlots<=360);

    // Pending jobs contain no actors and belong to one opportunity. Invalidate
    // one camera request without cancelling the other independently due event.
    Reset(714);
    TestEqual(TEXT("The first bounded planning slice cannot expose a partial ring"),M->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing,INDEX_NONE,0),0);
    TestTrue(TEXT("The first opportunity retains its pending work without spending population"),RogueEnemyFormations::IsTerrainRingPlanPending(M,0)&&M->Enemies.IsEmpty());
    TestEqual(TEXT("An independent opportunity also starts without partial actors"),M->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing,INDEX_NONE,1),0);
    TestTrue(TEXT("Both opportunity keys may retain independent pending jobs"),RogueEnemyFormations::IsTerrainRingPlanPending(M,0)&&RogueEnemyFormations::IsTerrainRingPlanPending(M,1)&&M->Enemies.IsEmpty());
    const auto InvalidCamera=RogueEnemyFormations::PlanTerrainRing(M,Hero->GetActorLocation(),50000.f,30.f,16.f/9.f,0);
    TestTrue(TEXT("An unsupported camera cancels its stale job without cancelling another event"),!InvalidCamera.IsValid()&&!RogueEnemyFormations::IsTerrainRingPlanPending(M,0)&&RogueEnemyFormations::IsTerrainRingPlanPending(M,1)&&M->Enemies.IsEmpty());

    // Change the world/run snapshot before that surviving job can commit. Its
    // completed result must use the current camera and origin, not old samples.
    M->RunId=FGuid::NewGuid();M->RunSeed=170218;Hero->SetActorLocation(FVector(3072,-1536,0));Hero->Camera->SetOrthoWidth(1107.f);
    const int32 LifecycleCount=RogueRingValidation::FinishPending(M,[&]{return M->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing,INDEX_NONE,1);},1);
    bool CurrentSnapshot=LifecycleCount>0&&F.HasCompleteRings(1,ReservedSlots)&&!RogueEnemyFormations::IsTerrainRingPlanPending(M,1);
    for(const ARogueEnemy* E:M->Enemies)if(IsValid(E))CurrentSnapshot&=RogueEnemyFormations::RingFootprintOutsideView(E->GetActorLocation()-Hero->GetActorLocation(),1107.f);
    TestTrue(TEXT("Only a complete revalidated ring commits after the pending run, seed, camera and player origin change"),CurrentSnapshot);
    Reset(714);M->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing,INDEX_NONE,0);M->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing,INDEX_NONE,1);
    RogueEnemyFormations::CancelTerrainRingPlans(M);
    TestTrue(TEXT("Explicit cancellation clears all pending opportunity work without actors or delivery"),!RogueEnemyFormations::IsTerrainRingPlanPending(M,0)&&!RogueEnemyFormations::IsTerrainRingPlanPending(M,1)&&M->Enemies.IsEmpty()&&!M->ShieldRingDelivered[0]&&!M->ShieldRingDelivered[1]);
    M->SpawnEncounterFormation(ERogueEncounterFormation::ShieldRing,INDEX_NONE,0);Reset(714);
    TestTrue(TEXT("Starting a new run discards old pending geometry and retains fresh reward identities"),!RogueEnemyFormations::IsTerrainRingPlanPending(M,0)&&!RogueEnemyFormations::IsTerrainRingPlanPending(M,1)&&M->Enemies.IsEmpty()&&!M->ShieldRingDelivered[0]&&!M->ShieldRingDelivered[1]);

    // A completed proof may wait for the player to return, but it is not a
    // delivery and must never survive a different run/camera/world snapshot.
    const auto CacheDisplacedProof=[&](int32 Opportunity)
    {
        for(int32 Attempt=0;Attempt<24;++Attempt)
        {
            Hero->SetActorLocation(FVector::ZeroVector);M->RunTime+=1.f/60.f;
            auto Unexpected=RogueEnemyFormations::PlanTerrainRing(M,Hero->GetActorLocation(),1500.f,30.f,16.f/9.f,Opportunity);
            if(Unexpected.IsValid())return false; // The first slice must not publish unfinished work.
            Hero->SetActorLocation(FVector(5000,0,0));
            for(int32 Slice=0;Slice<2048&&RogueEnemyFormations::IsTerrainRingPlanPending(M,Opportunity);++Slice)
            {
                M->RunTime+=1.f/60.f;
                Unexpected=RogueEnemyFormations::PlanTerrainRing(M,Hero->GetActorLocation(),1500.f,30.f,16.f/9.f,Opportunity);
                if(Unexpected.IsValid()||!M->Enemies.IsEmpty())return false;
                if(RogueEnemyFormations::GetCachedTerrainRingPlanCount(M,Opportunity)>0)return true;
            }
        }
        return false;
    };
    const auto RewardsUntouched=[&]()
    {return M->Enemies.IsEmpty()&&M->RingsSpawned==0&&!M->ShieldRingDelivered[0]&&!M->ShieldRingDelivered[1];};
    Reset(714);
    if(!TestTrue(TEXT("A fully proved old-position ring stays unpublished after the player leaves its enclosure"),CacheDisplacedProof(0)))return false;
    TestTrue(TEXT("Cached geometry is bounded and does not count as active planning or spent rewards"),
        RogueEnemyFormations::GetCachedTerrainRingPlanCount(M,0)==1&&!RogueEnemyFormations::IsTerrainRingPlanPending(M,0)&&RewardsUntouched());
    if(!TestTrue(TEXT("The second opportunity can retain its own displaced proof"),CacheDisplacedProof(1)))return false;
    Hero->SetActorLocation(FVector::ZeroVector);M->RunTime+=1.f/60.f;
    const auto Reused=RogueEnemyFormations::PlanTerrainRing(M,Hero->GetActorLocation(),1500.f,30.f,16.f/9.f,0);
    bool CompleteCached=Reused.IsValid()&&Reused->RingStarts.Num()==2&&Reused->RingCounts.Num()==2&&
        !Reused->Frames.IsEmpty()&&Reused->RingCounts[0]>=3&&Reused->RingCounts[1]>=3&&
        Reused->RingCounts[0]+Reused->RingCounts[1]==Reused->Frames[0].Num();
    if(CompleteCached)for(const FVector& P:Reused->Frames[0])
        CompleteCached&=RogueEnemyFormations::RingFootprintOutsideView(Reused->AnchorOffset+P,1500.f,16.f/9.f)&&
            ARogueArena::IsPositionClear(Hero->GetActorLocation()+Reused->AnchorOffset+P,30.f,M);
    TestTrue(TEXT("Returning to the proved view reuses one complete wholly offscreen path without publishing actors"),CompleteCached&&RewardsUntouched());
    TestTrue(TEXT("Successful cache reuse clears only its own active and cached work"),
        RogueEnemyFormations::GetCachedTerrainRingPlanCount(M,0)==0&&!RogueEnemyFormations::IsTerrainRingPlanPending(M,0)&&
        RogueEnemyFormations::GetCachedTerrainRingPlanCount(M,1)==1);

    for(int32 Change=0;Change<5;++Change)
    {
        Reset(714);if(!TestTrue(TEXT("Cache invalidation starts from a completed unpublished proof"),CacheDisplacedProof(0)))return false;
        float Width=1500.f;
        if(Change==0)M->RunTime+=31.f; // Expiry uses playing time, not polling frequency.
        if(Change==1)M->RunId=FGuid::NewGuid();
        if(Change==2){Width=1107.f;Hero->Camera->SetOrthoWidth(Width);}
        if(Change==3)++M->RunSeed;
        if(Change==4)Reset(714);
        Hero->SetActorLocation(FVector(5000,0,0));M->RunTime+=1.f/60.f;
        const auto Stale=RogueEnemyFormations::PlanTerrainRing(M,Hero->GetActorLocation(),Width,30.f,16.f/9.f,0);
        TestTrue(*FString::Printf(TEXT("Expiry/run/camera/seed/reset invalidates cached absolute geometry without consuming a reward [case=%d]"),Change),
            !Stale.IsValid()&&RogueEnemyFormations::GetCachedTerrainRingPlanCount(M,0)==0&&RewardsUntouched());
    }
    Reset(714);auto* CacheTerrain=F.World->SpawnActor<ARogueArena>();
    if(!TestNotNull(TEXT("Cache rebase uses a real streamed arena"),CacheTerrain))return false;
    CacheTerrain->SetActorTickEnabled(false);CacheTerrain->SetSanctuary(false);CacheTerrain->RefreshStreaming(FVector::ZeroVector,true);
    if(!TestTrue(TEXT("A streamed-terrain proof can also remain unpublished after leaving its view"),CacheDisplacedProof(0)))return false;
    Hero->SetActorLocation(FVector(26000,0,0));CacheTerrain->RebaseIfNeeded();
    TestTrue(TEXT("The cache invalidation fixture performed an actual world rebase"),CacheTerrain->RebaseCount>0&&CacheTerrain->LogicalOrigin!=FIntPoint::ZeroValue);
    RogueEnemyFormations::PlanTerrainRing(M,Hero->GetActorLocation(),1500.f,30.f,16.f/9.f,0);
    TestTrue(TEXT("A real origin shift discards old absolute cached paths while preserving both unconsumed opportunities"),
        RogueEnemyFormations::GetCachedTerrainRingPlanCount(M,0)==0&&RewardsUntouched());
    CacheTerrain->Destroy();Reset(714);

    for(int32 Seed:{714,131071,-1942731219})for(float Density:{1.f,1.5f})for(float Duration:{90.f,900.f})
    {
        Reset(Seed,Density,Density,Duration);
        At(Duration*.2f-.01f);TestEqual(TEXT("Authored ring never arrives before its proportional cue"),F.RingCount(),0);
        M->EncounterGraceUntil=Duration*.9f;
        At(Duration*.2f);
        TestTrue(TEXT("The first complete ring arrives on its own cue despite another event's collection grace"),M->ShieldRingDelivered[0]&&F.HasCompleteRings(1,ReservedSlots));
        const auto FirstGroups=F.RingGroups();const int32 FirstDelivered=F.RingCount();
        M->Phase=ERoguePhase::Paused;const float Before=M->RunTime;const float Retry=M->NextShieldRingAttempt[1];M->Tick(30.f);M->TickEncounterDirector(30.f);
        TestTrue(TEXT("Pause preserves both event identities and their playing clock"),M->RunTime==Before&&M->ShieldRingDelivered[0]&&!M->ShieldRingDelivered[1]&&M->NextShieldRingAttempt[1]==Retry&&F.RingCount()==FirstDelivered);
        M->Phase=ERoguePhase::Playing;
        At(Duration*.6f);
        TestTrue(TEXT("The second whole two-band enclosure arrives while the first remains intact"),M->ShieldRingDelivered[0]&&M->ShieldRingDelivered[1]&&F.HasCompleteRings(2,ReservedSlots));
        for(int32 Group:FirstGroups)TestTrue(TEXT("A later ring cannot replace an earlier event's living group"),F.RingGroups().Contains(Group));
        const int32 Delivered=F.RingCount();M->TickEncounterDirector(0.f);
        TestEqual(TEXT("Another frame cannot duplicate either delivered ring"),F.RingCount(),Delivered);
        TestEqual(TEXT("Ordinary shield rings create no Power Scroll rewards"),M->PowerScrolls->GetDefeatedEncounterCount(),0);
        TestEqual(TEXT("The run still owns exactly six logical power rewards"),M->PowerScrolls->GetRecordCount(),6);
    }

    // Only physical placement can delay an event. The failed identity survives
    // rebasing and pause and retries independently when valid space returns.
    Reset();Hero->Camera->SetOrthoWidth(50000.f);At(180.f,false);
    TestTrue(TEXT("An unsupported footprint cannot consume the first ring or create a partial one"),!M->ShieldRingDelivered[0]&&F.RingCount()==0&&M->NextShieldRingAttempt[0]>180.f);
    M->ApplyWorldOffset(FVector(1536,-1536,0),true);
    TestFalse(TEXT("A physically deferred request survives world rebasing"),M->ShieldRingDelivered[0]);
    M->Phase=ERoguePhase::Paused;const float Retry=M->NextShieldRingAttempt[0];M->Tick(30.f);
    TestTrue(TEXT("Pause cannot advance a deferred arrival's clock"),M->RunTime==180.f&&M->NextShieldRingAttempt[0]==Retry);
    M->Phase=ERoguePhase::Playing;Hero->Camera->SetOrthoWidth(1500.f);At(181.1f);
    TestTrue(TEXT("The same event retries as one complete enclosure after physical capacity returns"),M->ShieldRingDelivered[0]&&F.HasCompleteRings(1,ReservedSlots));

    Reset();At(179.f);M->Expedition->BeginEncounter(FIntPoint(91,91),ERogueWorldSite::SurvivalTrial,FVector::ZeroVector);
    if(!TestTrue(TEXT("Real trial fixture is active"),M->Expedition->HasActiveEncounter()))return false;
    At(180.f);
    TestTrue(TEXT("An active trial cannot hold the first scheduled ring"),M->Expedition->HasActiveEncounter()&&M->ShieldRingDelivered[0]&&F.HasCompleteRings(1,ReservedSlots));
    M->Expedition->FinishEncounter(false);At(400.f);
    TestTrue(TEXT("Trial completion cannot replay a delivered ring"),M->ShieldRingDelivered[0]&&!M->ShieldRingDelivered[1]&&F.HasCompleteRings(1,ReservedSlots));

    Reset();At(179.f);const FVector Crowd(100,0,0);const int32 CrowdSize=M->GetEnemyPopulationLimit();
    for(int32 I=0;I<CrowdSize;++I)if(!M->SpawnEnemy(0,&Crowd))return false;
    const auto OriginalCrowd=M->Enemies;
    M->SpawnCountdown=0.f;At(180.f);
    TestTrue(TEXT("A full ordinary crowd cannot starve the complete ring's dedicated bounded allowance"),
        F.HasCompleteRings(1,ReservedSlots)&&M->ShieldRingDelivered[0]&&
        M->GetOrdinaryEnemyPopulationCount()==CrowdSize&&M->Enemies.Num()==CrowdSize+F.RingCount()&&M->Enemies.Num()<=M->GetTotalEnemyPopulationLimit());
    bool Preserved=true;for(const auto& E:OriginalCrowd)Preserved&=IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed()&&M->Enemies.Contains(E);
    TestTrue(TEXT("Ring capacity preserves every existing ordinary actor without kills or deletion"),Preserved);
    TestNull(TEXT("An ordinary spawn cannot claim the ring-only allowance"),M->SpawnEnemy(0,&Crowd));
    TestNull(TEXT("A shield spawn outside the complete transaction also cannot claim ring capacity"),M->SpawnEnemy(ARogueEnemy::ShieldSkeletonKind,&Crowd));
    At(540.f);
    TestTrue(TEXT("The second ring has independent capacity even beside a full crowd and earlier complete ring"),F.HasCompleteRings(2,ReservedSlots)&&M->GetAllocatedRingPopulationCount()<=720&&M->GetOrdinaryEnemyPopulationCount()==CrowdSize);
    M->Enemies.Remove(OriginalCrowd[0]);OriginalCrowd[0]->Destroy();
    TestNotNull(TEXT("A newly freed ordinary slot remains usable while both rings are alive"),M->SpawnEnemy(0,&Crowd));
    TestTrue(TEXT("Ordinary and total population bounds both hold after refill"),M->GetOrdinaryEnemyPopulationCount()==CrowdSize&&M->Enemies.Num()<=M->GetTotalEnemyPopulationLimit());

    Reset();M->EncounterGraceUntil=740.f;At(730.f);
    TestTrue(TEXT("Two missed cues retain two independent complete event identities"),M->ShieldRingDelivered[0]&&M->ShieldRingDelivered[1]&&F.HasCompleteRings(2,ReservedSlots));
    const int32 LateCount=F.RingCount();At(741.f);TestEqual(TEXT("Late catch-up never repeats either ring next frame"),F.RingCount(),LateCount);

    Reset();M->bPowerEncounterScheduleActive=true;At(180.f);
    auto* Champion=M->GetPowerEncounterEnemy(0);
    if(!TestNotNull(TEXT("An overdue Power Scroll champion keeps its independent arrival"),Champion))return false;
    TestTrue(TEXT("A complete ring and the champion can arrive without consuming either reward"),F.HasCompleteRings(1,ReservedSlots)&&M->ShieldRingDelivered[0]&&!Champion->bDead&&M->PowerScrolls->GetDefeatedEncounterCount()==0);
    Champion->DefeatByOdynLightning();At(187.9f);
    TestTrue(TEXT("Champion collection grace preserves the delivered ring identity"),M->ShieldRingDelivered[0]&&!M->ShieldRingDelivered[1]);
    TestEqual(TEXT("Champion collection grace cannot replay the living ring"),M->RingsSpawned,1);
    TestTrue(TEXT("Champion collection grace preserves both complete physical ranks"),F.HasCompleteRings(1,ReservedSlots));
    AddInfo(FString::Printf(TEXT("Champion-grace geometry: complete=%d old_all_body_clearance=%d %s"),
        F.HasCompleteRings(1,ReservedSlots)?1:0,F.HasCompleteRings(1,ReservedSlots,true)?1:0,*F.DescribeSoftContacts()));
    TestEqual(TEXT("Ring delivery does not duplicate or consume a second power reward"),M->PowerScrolls->GetDefeatedEncounterCount(),1);

    Reset();At(900.f);
    TestNotNull(TEXT("Warden arrival remains independent of both missed ring cues"),M->Boss.Get());
    TestTrue(TEXT("Both missed ring identities arrive with the independently due Warden"),M->ShieldRingDelivered[0]&&M->ShieldRingDelivered[1]);
    TestEqual(TEXT("Late Warden arrival retains exactly two delivered ring opportunities"),M->RingsSpawned,2);
    TestTrue(TEXT("The Warden coexists with both complete physical enclosures"),F.HasCompleteRings(2,ReservedSlots));
    AddInfo(FString::Printf(TEXT("Warden catch-up geometry: complete=%d old_all_body_clearance=%d %s"),
        F.HasCompleteRings(2,ReservedSlots)?1:0,F.HasCompleteRings(2,ReservedSlots,true)?1:0,*F.DescribeSoftContacts()));
    Reset();TestTrue(TEXT("A new run restores both fresh ring identities and retry clocks"),!M->ShieldRingDelivered[0]&&!M->ShieldRingDelivered[1]&&M->NextShieldRingAttempt[0]==0.f&&M->NextShieldRingAttempt[1]==0.f);

    // Exercise the normal scheduler on unchanged production terrain, following
    // reachable routes rather than teleporting a ring onto cleared test ground.
    for(int32 Seed:{714,170218,131071})for(float Density:{1.f,1.5f})
    {
        Reset(Seed,Density,Density);auto* Terrain=F.World->SpawnActor<ARogueArena>();
        if(!TestNotNull(TEXT("Production terrain fixture"),Terrain))return false;
        Terrain->SetActorTickEnabled(false);Terrain->SetSanctuary(false);
        FVector Position=FVector::ZeroVector;int32 Attempts=0;Terrain->RefreshStreaming(Position,true);
        const FVector Goals[]={FVector(3072,0,0),FVector::ZeroVector,FVector(-3072,0,0),FVector::ZeroVector,
            FVector(0,3072,0),FVector::ZeroVector,FVector(0,-3072,0),FVector::ZeroVector};
        for(const FVector Goal:Goals)
        {
            if(F.RingCount()>0)break;
            for(int32 Step=0;Step<768&&F.RingCount()==0;++Step)
            {
                if(Step%16==0)
                {
                    Terrain->RefreshStreaming(Position,true);At(180.f+1.1f*Attempts++);
                    if(F.RingCount()>0)break;
                    TestTrue(TEXT("A failed production scheduler attempt retains one complete request"),!M->ShieldRingDelivered[0]&&M->Enemies.IsEmpty());
                }
                const FVector Aim=ARogueArena::FindGroundSteeringTarget(Position,Goal,24.f,Terrain);
                const FVector Next=ARogueArena::ResolveMovement(Position,Position+(Aim-Position).GetSafeNormal2D()*16.f,24.f,Terrain);
                if(Next.Equals(Position,.01f)||FVector::Dist2D(Position,Goal)<20.f)break;
                Position=Next;Hero->SetActorLocation(Position);Terrain->RefreshStreaming(Position,false);
            }
        }
        const int32 Count=F.RingCount();
        AddInfo(FString::Printf(TEXT("Scheduler ring: seed %d, density %.1f, %d members, %d attempts at %.1f, %.1f."),Seed,Density,Count,Attempts,Position.X,Position.Y));
        TestTrue(TEXT("Normal scheduling delivers both complete bands across terrain seeds and difficulty ranks"),Count>0&&Count<=ReservedSlots&&Count<=360&&M->ShieldRingDelivered[0]);
        bool Complete=Count>0;
        TArray<const ARogueEnemy*> Ring;for(const ARogueEnemy* E:M->Enemies)if(E->IsIntactShieldRingMember())Ring.Add(E);
        Ring.Sort([](const ARogueEnemy& A,const ARogueEnemy& B){return A.GetFormationSnapshot().Slot<B.GetFormationSnapshot().Slot;});
        const auto Path=Ring.IsEmpty()?TSharedPtr<const FRogueShieldRingPath>():Ring[0]->GetFormationSnapshot().TerrainPath;
        const bool TwoBands=Path.IsValid()&&Path->RingStarts.Num()==2&&Path->RingCounts.Num()==2&&Path->RingCounts[0]>=3&&Path->RingCounts[1]>=3&&Path->RingCounts[0]+Path->RingCounts[1]==Count&&
            Path->RingStarts[0]==0&&Path->RingStarts[1]==Path->RingCounts[0]&&!Path->NominalRadii.IsEmpty()&&Path->NominalRadii.Num()==Path->Frames.Num();
        Complete&=TwoBands;
        if(TwoBands)Complete&=Path->NominalRadii[0].X>0.f&&Path->NominalRadii[0].Y>Path->NominalRadii[0].X;
        const FVector Anchor=TwoBands?Position+Path->AnchorOffset:Position;int32 Visible[2]={0,0};
        for(const ARogueEnemy* E:M->Enemies)
        {
            Complete&=E->IsIntactShieldRingMember()&&E->GetFormationSnapshot().MemberCount==Count&&E->GetFormationSnapshot().TerrainPath==Path&&E->GetFormationSnapshot().Anchor.Equals(Anchor)&&
                ARogueArena::IsPositionClear(E->GetActorLocation(),E->CollisionRadius,Terrain);
            if(!TwoBands)continue;
            const int32 Band=Path->RingForSlot(E->GetFormationSnapshot().Slot);
            if(Band<0||Band>=2){Complete=false;continue;}
            Visible[Band]+=Hero->IsPointInCombatView(E->GetActorLocation(),0.f)?1:0;
            Complete&=E->BlocksPlayerMovement()&&RogueEnemyFormations::RingFootprintOutsideView(E->GetActorLocation()-Position,1500.f);
        }
        Complete&=Visible[0]==0&&Visible[1]==0;
        for(int32 Index=0;TwoBands&&Index<Ring.Num();++Index)
        {
            const int32 Band=Path->RingForSlot(Index),Next=Path->NextSlot(Index);
            if(Band<0||Band>=2||!Ring.IsValidIndex(Next)){Complete=false;continue;}
            const auto* A=Ring[Index];const auto* B=Ring[Next];const float Radius=Band==0?float(Path->NominalRadii[0].X):float(Path->NominalRadii[0].Y);
            Complete&=Path->RingForSlot(Next)==Band&&FVector::Dist2D(A->GetActorLocation(),B->GetActorLocation())<=84.1f&&RogueRingValidation::ClosedLink(Terrain,A->GetActorLocation(),B->GetActorLocation(),A->CollisionRadius)&&
                FMath::Abs(FVector::Dist2D(A->GetActorLocation(),Anchor)-Radius)<=FMath::Min(144.f,Radius*.12f)+.1f;
            for(int32 Other=Index+1;Other<Ring.Num();++Other)
                Complete&=FVector::Dist2D(A->GetActorLocation(),Ring[Other]->GetActorLocation())>=A->CollisionRadius+Ring[Other]->CollisionRadius+1.9f;
        }
        TestTrue(TEXT("Every scheduled shield belongs to two concentric circular bands with separate closure, clearance and fully offscreen arrival"),Complete);
        F.Clear();Terrain->Destroy();
    }
    return true;
}
#endif
