#include "RogueShieldPincerSchedule.h"
#include "RogueGameMode.h"
#include "RogueEnemyFormations.h"
#include "RogueHero.h"
#include "Camera/CameraComponent.h"

int32 ARogueGameMode::GetAllocatedPincerPopulationCount() const
{
    int32 Count=0;
    for(const auto& Ref:PincerActors)
        if(const auto* E=Ref.Get();IsValid(E)&&!E->bDead&&!E->IsActorBeingDestroyed())++Count;
    return Count;
}

void ARogueGameMode::TickShieldPincerSchedule()
{
    if(!IsAshenDunes()||Phase!=ERoguePhase::Playing||bInSanctuary||bVictoryPending||!Hero)return;
    for(int32 I=0;I<RogueShieldPincerSchedule::OpportunityCount;++I)
    {
        if(ShieldPincerDelivered[I]||ShieldPincerExpired[I]||RunTime<RogueShieldPincerSchedule::Due(I,RunDuration))continue;
        if(RunTime>=RogueShieldPincerSchedule::Deadline(I,RunDuration))
        {
            RogueEnemyFormations::CancelShieldPincerPlans(this);
            ShieldPincerExpired[I]=true;
            UE_LOG(LogTemp,Display,TEXT("SHIELD PINCER expired opportunity=%d attempts=%d last=%s time=%.1f"),I,PincerAttempts[I],*PincerLastReason[I].ToString(),RunTime);
            PincerLastReason[I]=TEXT("Expired");continue;
        }
        if(RunTime<NextShieldPincerAttempt[I])continue;
        SpawnShieldPincer(I);
        NextShieldPincerAttempt[I]=RogueEnemyFormations::IsShieldPincerPlanPending(this)?RunTime:RunTime+.75f;
    }
}

int32 ARogueGameMode::SpawnShieldPincer(int32 OpportunityIndex)
{
    if(OpportunityIndex<0||OpportunityIndex>=2||!IsAshenDunes()||Phase!=ERoguePhase::Playing||
        bInSanctuary||bVictoryPending||!Hero||ShieldPincerDelivered[OpportunityIndex]||ShieldPincerExpired[OpportunityIndex]||
        RunTime<RogueShieldPincerSchedule::Due(OpportunityIndex,RunDuration)||
        RunTime>=RogueShieldPincerSchedule::Deadline(OpportunityIndex,RunDuration))return 0;
    if(!RogueEnemyFormations::IsShieldPincerPlanPending(this))++PincerAttempts[OpportunityIndex];
    const float Width=Hero->Camera?Hero->Camera->OrthoWidth:1500.f;
    const float Radius=EnemyArchetypes.IsValidIndex(ARogueEnemy::ShieldSkeletonKind)?EnemyArchetypes[ARogueEnemy::ShieldSkeletonKind].Radius:30.f;
    const float Aspect=RogueEnemyFormations::ViewAspect(this);
    const int32 Allocated=GetAllocatedPincerPopulationCount();
    const int32 PopulationCeiling=FMath::Min(GetTotalEnemyPopulationLimit(),
        Enemies.Num()+FMath::Max(0,RogueShieldPincerSchedule::ReservedPopulation-Allocated));
    const int32 Expected=RogueEnemyFormations::PincerReservationCount(Width,Radius,Aspect);
    if(GetEnemyPopulationLimit()<=0||Expected<=0||Expected>RogueShieldPincerSchedule::MaximumPerFormation||
        Expected>PopulationCeiling-Enemies.Num())
    {PincerLastReason[OpportunityIndex]=TEXT("Capacity");return 0;}
    const auto Path=RogueEnemyFormations::PlanShieldPincer(this,Hero->GetActorLocation(),Width,Radius,Aspect);
    if(!Path.IsValid()||Path->Frames.Num()<2||Path->Frames[0].Num()!=Expected)
    {PincerLastReason[OpportunityIndex]=RogueEnemyFormations::IsShieldPincerPlanPending(this)?TEXT("Planning"):TEXT("Terrain");return 0;}
    const FVector Anchor=Hero->GetActorLocation()+Path->AnchorOffset;
    // Older formations never gate this clock. They only occupy their actual
    // bodies: retry a colliding placement rather than materializing inside one.
    for(const FVector& Relative:Path->Frames[0])
        for(const ARogueEnemy* Other:Enemies)
            if(IsValid(Other)&&Other->BlocksPlayerMovement()&&FVector::DistSquared2D(Anchor+Relative,Other->GetActorLocation())<
                FMath::Square(Radius+Other->CollisionRadius+2.f))
            {PincerLastReason[OpportunityIndex]=TEXT("Occupied");return 0;}
    TGuardValue<int32> Allocation(ShieldPincerSpawnPopulationLimit,PopulationCeiling);
    const int32 GroupId=++NextFormationId;
    TArray<ARogueEnemy*> Members;Members.Reserve(Expected);
    for(int32 Slot=0;Slot<Expected;++Slot)
    {
        const FVector Position=Anchor+Path->Frames[0][Slot];
        auto* E=SpawnEnemy(ARogueEnemy::ShieldSkeletonKind,&Position);
        if(!E||!E->GetActorLocation().Equals(Position,.1f))
        {
            if(E){PincerActors.Remove(E);Enemies.Remove(E);E->Destroy();}
            for(auto* Member:Members){PincerActors.Remove(Member);Enemies.Remove(Member);Member->Destroy();}
            InvalidateEnemySeparation();PincerLastReason[OpportunityIndex]=TEXT("SpawnFailed");return 0;
        }
        Members.Add(E);
        const FVector Direction=(Path->Frames[1][Slot]-Path->Frames[0][Slot]).GetSafeNormal2D();
        E->ConfigureFormation(ERogueEnemyFormationRole::ShieldPincer,Anchor,Direction,Slot,Expected,
            Path->Frames[0][Slot].Size2D(),1.f,0.f,GroupId);
    }
    // Publish the shared plan only after all eight ranks exist. The state is
    // consumed on delivery, never on a failed plan or partial actor transaction.
    for(auto* E:Members)E->SetShieldPincerPath(Path);
    ShieldPincerDelivered[OpportunityIndex]=true;PincerSpawnTime[OpportunityIndex]=RunTime;
    PincerLastReason[OpportunityIndex]=TEXT("Delivered");
    Announce(TEXT("SHIELD PINCER / Break a path through the shield ranks"),5.f);
    UE_LOG(LogTemp,Display,TEXT("SHIELD PINCER delivered opportunity=%d time=%.1f members=%d columns=%d"),OpportunityIndex,RunTime,Expected,Path->Columns);
    return Expected;
}

FString ARogueGameMode::GetShieldPincerDeliveryReport() const
{
    if(!IsAshenDunes())return FString();
    FString Result=TEXT("\nSHIELD PINCER DELIVERY\n");
    for(int32 I=0;I<2;++I)
        Result+=FString::Printf(TEXT("Opportunity %d | Due: %.1fs | Delivered: %s | Expired: %s | Attempts: %d | Spawn: %.1fs | Last result: %s\n"),
            I+1,RogueShieldPincerSchedule::Due(I,RunDuration),ShieldPincerDelivered[I]?TEXT("yes"):TEXT("no"),
            ShieldPincerExpired[I]?TEXT("yes"):TEXT("no"),PincerAttempts[I],PincerSpawnTime[I],*PincerLastReason[I].ToString());
    return Result;
}
