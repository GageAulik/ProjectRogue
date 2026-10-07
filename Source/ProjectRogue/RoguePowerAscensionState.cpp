#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RoguePursuit.h"
#include "RogueArena.h"
#include "RoguePickup.h"
#include "RoguePowerScrolls.h"
#include "RogueExpedition.h"
#include "RogueMaps.h"
#include "RogueCausewayWorld.h"
#include "RogueRunReport.h"
#include "EngineUtils.h"
#include "Engine/World.h"

FName URogueDivinity::ResolveEvolutionParent(FName Id) const
{
    const auto Category=GetCategory(Id);
    const FName Parent=Category==ERoguePowerCategory::Power?Id:
        Category==ERoguePowerCategory::PowerUpgrade?GetPowerParent(Id):NAME_None;
    return RoguePowerAscension::SupportsParent(Parent)&&GetRank(Parent)>0?Parent:NAME_None;
}
int32 URogueDivinity::GetEvolutionImprovementCount(FName Id) const
{return EvolutionImprovements.FindRef(ResolveEvolutionParent(Id));}
FName URogueDivinity::GetAscensionId(FName Id) const {return ChosenAscensions.FindRef(Id);}
int32 URogueDivinity::GetAscensionBranch(FName Id) const
{const auto* D=RoguePowerAscension::Find(GetAscensionId(Id));return D?D->Branch:0;}
bool URogueDivinity::IsEvolutionEligible(FName Id) const
{return ResolveEvolutionParent(Id)==Id&&GetEvolutionImprovementCount(Id)>=3&&GetAscensionId(Id).IsNone();}
TArray<FName> URogueDivinity::GetEligibleEvolutionPowers() const
{
    TArray<FName> Result;
    for(FName Id:GetAcquiredPowerIds())if(IsEvolutionEligible(Id))Result.Add(Id);
    return Result;
}
int32 URogueDivinity::GetUnfundedEvolutionPowerCount() const
{return FMath::Max(0,GetEligibleEvolutionPowers().Num()-DivineSparkCount);}
bool URogueDivinity::CanCollectDivineSpark(int64 Id) const
{
    const auto* Record=DivineSparkRecords.FindByPredicate([Id](const FDivineSparkRecord& R){return R.Id==Id;});
    return Record&&Record->bPlaced&&!Record->bCollected&&Record->bUnsealed&&GetUnfundedEvolutionPowerCount()>0;
}
void URogueDivinity::RefreshDivineSparkAvailability()
{
    for(const auto& Record:DivineSparkRecords)if(auto* Actor=Record.Actor.Get())
        Actor->SetDivineSparkShielded(!CanCollectDivineSpark(Record.Id));
}
void URogueDivinity::RecordEvolutionImprovement(FName Id,int32 OldRank)
{
    // Called only after AcquireChoice validated and committed a meaningful purchase.
    // Acquiring a parent is the starting point, never its first improvement.
    if(GetCategory(Id)==ERoguePowerCategory::Power&&OldRank<=0)return;
    const FName Parent=ResolveEvolutionParent(Id);if(Parent.IsNone())return;
    int32& Count=EvolutionImprovements.FindOrAdd(Parent);
    if(Count>=3)return;
    if(++Count!=3)return;
    RefreshDivineSparkAvailability();
    if(Mode&&RogueMaps::EvolutionOpportunities(Mode->GetActiveMapId())==0)return;
    const int32 Index=FindPower(Parent);
    const FString Notice=GetDefinitions()[Index].Name+TEXT(" can now evolve.")+
        (DivineSparkCount>0?TEXT(" Open your Powers to spend a Divine Spark."):TEXT(" Find a Divine Spark."));
    const FString Previous=GetEvolutionNotice();
    // Readiness precedes generic collection/awakening notices. Preserve the
    // order and remaining reading time of already queued readiness notices.
    TArray<FString> Ordered;Ordered.Reserve(EvolutionNotices.Num()+1);
    for(const FString& Pending:EvolutionNotices)if(Pending.Contains(TEXT(" can now evolve.")))Ordered.Add(Pending);
    Ordered.Add(Notice);
    for(const FString& Pending:EvolutionNotices)if(!Pending.Contains(TEXT(" can now evolve.")))Ordered.Add(Pending);
    EvolutionNotices=MoveTemp(Ordered);
    if(GetEvolutionNotice()!=Previous)EvolutionNoticeRemaining=8.f;
}
FString URogueDivinity::GetEvolutionProgressText(FName Id,bool bPreview) const
{
    const FName Parent=ResolveEvolutionParent(Id);if(Parent.IsNone())return FString();
    if(const auto* E=RoguePowerAscension::Find(GetAscensionId(Parent)))return TEXT("Evolution: ")+E->Name;
    if(Mode&&RogueMaps::EvolutionOpportunities(Mode->GetActiveMapId())==0)return FString();
    const int32 Count=GetEvolutionImprovementCount(Parent);
    if(Count>=3)return TEXT("Eligible for Evolution");
    return bPreview?FString::Printf(TEXT("Evolution progress: %d/3 → %d/3"),Count,Count+1):
        FString::Printf(TEXT("Evolution progress: %d/3 upgrades"),Count);
}
FString URogueDivinity::DescribeChoice(int32 Slot) const
{
    FString Text=DescribeChoiceEffect(Slot);
    if(!Mode||GetChoiceSource()!=ERogueChoiceSource::LevelUp||!Mode->BoonChoices.IsValidIndex(Slot))return Text;
    const int32 Index=Mode->BoonChoices[Slot];if(!GetDefinitions().IsValidIndex(Index))return Text;
    const FString Progress=GetEvolutionProgressText(GetDefinitions()[Index].Id,true);
    if(!Progress.IsEmpty())Text+=TEXT("\n\n")+Progress;
    return Text;
}
bool URogueDivinity::TryAscend(FName Id)
{
    const auto* Definition=RoguePowerAscension::Find(Id);
    if(!Mode||Mode->bInSanctuary||!Mode->bRunOverviewOpen||Mode->Phase!=ERoguePhase::Paused||
        DivineSparkCount<=0||!Definition||!IsEvolutionEligible(Definition->ParentId))return false;
    // Commit ownership and payment together; repeat input cannot spend twice.
    ChosenAscensions.Add(Definition->ParentId,Id);--DivineSparkCount;
    const bool bMandatory=bEvolutionChoiceRequired;bEvolutionChoiceRequired=false;
    RefreshDivineSparkAvailability();
    if(Mode->RunReport)Mode->RunReport->RecordEvolution(Definition->ParentId,Id,Mode->RunTime);
    if(Mode->Hero)Mode->Hero->RefreshStats();
    if(bMandatory)Mode->ToggleRunOverview();
    EvolutionNotices.Add(Definition->Name+TEXT(" awakened."));
    if(EvolutionNotices.Num()==1)EvolutionNoticeRemaining=8.f;
    return true;
}
FString URogueDivinity::GetEvolutionNotice() const
{return EvolutionNotices.IsEmpty()?FString():EvolutionNotices[0];}
void URogueDivinity::TickEvolutionNotice(float Dt)
{
    if(EvolutionNotices.IsEmpty())return;
    EvolutionNoticeRemaining-=FMath::Max(0.f,Dt);
    if(EvolutionNoticeRemaining<=0.f){EvolutionNotices.RemoveAt(0);EvolutionNoticeRemaining=8.f;}
}
void URogueDivinity::ResetAscensionState()
{
    for(auto& Record:DivineSparkRecords)
    {
        if(auto* Actor=Record.Actor.Get())Actor->Destroy();
        for(auto& Guard:Record.Guards)if(auto* Enemy=Guard.Actor.Get())
        {if(Mode)Mode->Enemies.Remove(Enemy);Enemy->Destroy();}
    }
    DivineSparkRecords.Reset();SparkArena.Reset();EvolutionImprovements.Reset();ChosenAscensions.Reset();
    PowerCadenceInvestment.Reset();PowerCadenceImprovements.Reset();TriggerCadenceCredit.Reset();
    EvolutionNotices.Reset();EvolutionNoticeRemaining=0.f;DivineSparkCount=0;
    bDivineSparkStarted=false;bEvolutionChoiceRequired=false;SparkRefreshCountdown=0.f;
    SparkSpawnLogical=SparkEngineOffset=FVector::ZeroVector;
    // NextDivineSparkRewardId deliberately survives resets to reject old actor callbacks.
}
FVector URogueDivinity::SparkToLogical(const FVector& P) const
{
    const auto* Arena=SparkArena.Get();
    return P+SparkEngineOffset+(Arena?FVector(double(Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,
        double(Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0):FVector::ZeroVector);
}
FVector URogueDivinity::SparkToLocal(const FVector& P) const{return P-SparkToLogical(FVector::ZeroVector);}
void URogueDivinity::ApplyDivineSparkWorldOffset(const FVector& Offset,bool bWorldShift)
{if(bWorldShift)SparkEngineOffset-=Offset;}
void URogueDivinity::StartDivineSpark()
{
    if(bDivineSparkStarted||!Mode||!Mode->Hero||Mode->bInSanctuary||RogueMaps::EvolutionOpportunities(Mode->GetActiveMapId())<=0)return;
    for(TActorIterator<ARogueArena> It(Mode->GetWorld());It;++It){SparkArena=*It;break;}
    bDivineSparkStarted=true;
    SparkSpawnLogical=SparkToLogical(Mode->Hero->GetActorLocation());
    DivineSparkRecords.SetNum(RogueMaps::EvolutionOpportunities(Mode->GetActiveMapId()));
    for(int32 Index=0;Index<DivineSparkRecords.Num();++Index)
    {DivineSparkRecords[Index].Id=NextDivineSparkRewardId++;PlaceDivineSpark(Index);}
    TickDivineSpark(0.f);
}
bool URogueDivinity::PlaceDivineSpark(int32 Index)
{
    if(!Mode||!Mode->PowerScrolls||!bDivineSparkStarted||!DivineSparkRecords.IsValidIndex(Index))return false;
    auto& Record=DivineSparkRecords[Index];if(Record.bPlaced)return true;
    if(RogueMaps::IsCauseway(Mode->GetActiveMapId()))
    {
        Record.LogicalPosition=FVector((Index==0?-1.:1.)*RogueCausewayWorld::DivineSparkDistance,0,0);
        RogueCausewayWorld::Route(SparkSpawnLogical,Record.LogicalPosition,Record.LogicalRoute,URoguePowerScrolls::GroundRadius);
        Record.bPlaced=RogueCausewayWorld::IsWalkable(Record.LogicalPosition,URoguePowerScrolls::GroundRadius);
        return Record.bPlaced;
    }
    const FVector Origin(FMath::RoundToDouble(SparkSpawnLogical.X/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,
        FMath::RoundToDouble(SparkSpawnLogical.Y/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,0);
    const FVector Directions[]={FVector(1,0,0),FVector(0,1,0),FVector(-1,0,0),FVector(0,-1,0)};
    const int32 First=ARogueArena::ChunkSeed(FIntPoint::ZeroValue,Mode->RunSeed^0x391ae4)%4;
    for(int32 Pass=0;Pass<2;++Pass)for(int32 I=0;I<4;++I)for(int32 Distance=21;Distance<=27;++Distance)
    {
        const FVector Direction=Directions[(First+I)%4],Destination=Origin+Direction*(Distance*ARogueArena::ChunkSize);
        bool bSeparated=true,bSharedDirection=false;
        for(int32 J=0;J<URoguePowerScrolls::ExplorationCount;++J)
        {
            const FVector Other=Mode->PowerScrolls->GetLogicalPosition(Mode->PowerScrolls->GetExplorationRewardId(J));
            bSeparated&=FVector::DistSquared2D(Destination,Other)>=FMath::Square(ARogueArena::ChunkSize*2.f);
            bSharedDirection|=FVector::DotProduct((Other-Origin).GetSafeNormal2D(),Direction)>.9f;
        }
        if(Mode->Expedition)
        {
            const FVector Other=Mode->Expedition->GetScarcityObjectiveLogicalPosition();
            bSeparated&=FVector::DistSquared2D(Destination,Other)>=FMath::Square(ARogueArena::ChunkSize*2.f);
            bSharedDirection|=FVector::DotProduct((Other-Origin).GetSafeNormal2D(),Direction)>.9f;
        }
        if(!bSeparated||bSharedDirection!=(Pass==1))continue;
        TArray<FVector> Route={SparkSpawnLogical};if(!Origin.Equals(SparkSpawnLogical,.01))Route.Add(Origin);
        for(int32 Step=1;Step<=Distance;++Step)Route.Add(Origin+Direction*(Step*ARogueArena::ChunkSize));
        bool bReachable=true;
        for(int32 Step=1;Step<Route.Num();++Step)
            if(!Mode->PowerScrolls->IsGroundSegmentClear(SparkToLocal(Route[Step-1]),SparkToLocal(Route[Step])))
            {bReachable=false;break;}
        if(!bReachable)continue;
        Record.LogicalPosition=Destination;Record.LogicalRoute=MoveTemp(Route);Record.bPlaced=true;return true;
    }
    return false;
}
int64 URogueDivinity::GetDivineSparkRewardId(int32 Index) const
{return DivineSparkRecords.IsValidIndex(Index)?DivineSparkRecords[Index].Id:0;}
int32 URogueDivinity::GetCollectedDivineSparkCount() const
{int32 Count=0;for(const auto& Record:DivineSparkRecords)Count+=Record.bCollected;return Count;}
ARoguePickup* URogueDivinity::GetDivineSparkActor(int32 Index) const
{auto* Actor=DivineSparkRecords.IsValidIndex(Index)?DivineSparkRecords[Index].Actor.Get():nullptr;return IsValid(Actor)&&!Actor->IsActorBeingDestroyed()?Actor:nullptr;}
bool URogueDivinity::GetDivineSparkMarker(FVector& Out,int32 Index) const
{
    if(!Mode||Mode->bInSanctuary||!DivineSparkRecords.IsValidIndex(Index))return false;
    const auto& Record=DivineSparkRecords[Index];if(!Record.bPlaced||Record.bCollected)return false;
    Out=SparkToLocal(Record.LogicalPosition);return true;
}
bool URogueDivinity::GetDivineSparkRoute(TArray<FVector>& Out,int32 Index) const
{
    Out.Reset();if(!DivineSparkRecords.IsValidIndex(Index)||!DivineSparkRecords[Index].bPlaced)return false;
    for(const FVector& P:DivineSparkRecords[Index].LogicalRoute)Out.Add(SparkToLocal(P));return true;
}
bool URogueDivinity::IsDivineSparkUnsealed(int32 Index) const
{return DivineSparkRecords.IsValidIndex(Index)&&DivineSparkRecords[Index].bUnsealed;}
int32 URogueDivinity::GetDivineSparkDefendersRemaining(int32 Index) const
{
    if(!DivineSparkRecords.IsValidIndex(Index))return 0;
    const auto& Record=DivineSparkRecords[Index];if(Record.bUnsealed)return 0;
    int32 Count=5;for(const auto& Guard:Record.Guards)Count-=Guard.bDefeated;return Count;
}
bool URogueDivinity::IsDivineSparkGuard(ARogueEnemy* Enemy) const
{
    if(!Enemy)return false;
    for(const auto& Record:DivineSparkRecords)for(const auto& Guard:Record.Guards)
        if(Guard.Actor.Get()==Enemy)return true;
    return false;
}
bool URogueDivinity::RecordDivineSparkGuardDefeat(ARogueEnemy* Enemy)
{
    if(!IsValid(Enemy)||!Enemy->bDead)return false;
    for(auto& Record:DivineSparkRecords)for(auto& Guard:Record.Guards)if(Guard.Actor.Get()==Enemy)
    {
        if(Guard.bDefeated)return false;
        Guard.bDefeated=true;
        if(Record.Guards.Num()==5&&!Record.Guards.ContainsByPredicate([](const FDivineSparkRecord::FGuard& G){return !G.bDefeated;}))
        {
            Record.bUnsealed=true;
            if(Mode&&Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("divine_spark_unsealed"),FName(*FString::Printf(TEXT("DivineSpark.%lld"),Record.Id)));
            RefreshDivineSparkAvailability();
            EvolutionNotices.Add(GetUnfundedEvolutionPowerCount()>0?TEXT("Divine Spark unsealed. Claim your Evolution."):
                TEXT("Guardians defeated. Upgrade a power three times to release the Spark."));
            if(EvolutionNotices.Num()==1)EvolutionNoticeRemaining=8.f;
        }
        return true;
    }
    return false;
}
void URogueDivinity::TickDivineSparkGuards(int32 Index,bool bNear)
{
    auto& Record=DivineSparkRecords[Index];if(Record.bUnsealed)return;
    if(Record.Guards.IsEmpty())
    {
        if(!bNear)return;
        Record.Guards.SetNum(5);
        for(int32 Slot=0;Slot<5;++Slot)
        {
            const double Angle=2.*PI*Slot/5.;
            Record.Guards[Slot].LogicalPosition=Record.LogicalPosition+FVector(FMath::Cos(Angle)*360.,FMath::Sin(Angle)*360.,0);
            Record.Guards[Slot].HomeLogicalPosition=Record.Guards[Slot].LogicalPosition;
        }
    }
    if(bNear&&!Record.bGuardNoticeShown)
    {
        Record.bGuardNoticeShown=true;
        EvolutionNotices.Add(TEXT("Divine Spark sealed. Defeat its five guardians."));
        if(EvolutionNotices.Num()==1)EvolutionNoticeRemaining=8.f;
    }
    const bool bCauseway=RogueMaps::IsCauseway(Mode->GetActiveMapId());
    const int32 CausewayKinds[]={ARogueEnemy::OathbreakerCaptainKind,ARogueEnemy::GraveCantorKind,
        ARogueEnemy::OathboundHopliteKind,ARogueEnemy::OathboundHopliteKind,ARogueEnemy::WingedKeresKind};
    const int32 DunesKinds[]={ARogueEnemy::BronzeGuardianKind,ARogueEnemy::BronzeSentinelKind,
        ARogueEnemy::BronzeSentinelKind,ARogueEnemy::EmberLamiaKind,ARogueEnemy::EmberLamiaKind};
    for(int32 Slot=0;Slot<Record.Guards.Num();++Slot)
    {
        auto& Guard=Record.Guards[Slot];if(Guard.bDefeated)continue;
        auto* Enemy=Guard.Actor.Get();
        if(IsValid(Enemy)&&!Enemy->IsActorBeingDestroyed())
        {
            // Only the real defeat callback can clear a slot. A removed actor
            // must be retried, never mistaken for a slain defender.
            if(Enemy->bDead)continue;
            Guard.LogicalPosition=SparkToLogical(Enemy->GetActorLocation());
            Guard.Health=Enemy->Health;Guard.MaxHealth=Enemy->MaxHealth;
            Guard.Shield=Enemy->Shield;Guard.MaxShield=Enemy->MaxShield;
            const bool bAwake=bNear||Enemy->bDivineSparkReturningHome||
                FVector::DistSquared2D(Enemy->GetActorLocation(),Enemy->DivineSparkGuardHome)>FMath::Square(1200.f)||
                !FRoguePursuit::IsOutsideView(Mode->Hero,Enemy->GetActorLocation(),200.f);
            if(!bAwake&&Enemy->IsActorTickEnabled())Enemy->CancelSpecialAttack();
            Enemy->SetActorTickEnabled(bAwake);continue;
        }
        if(!bNear)continue;
        FVector Position=SparkToLocal(Guard.LogicalPosition);
        const int32 Kind=bCauseway?CausewayKinds[Slot]:DunesKinds[Slot];
        const float Radius=Mode->EnemyArchetypes.IsValidIndex(Kind)?Mode->EnemyArchetypes[Kind].Radius:40.f;
        bool bClear=ARogueArena::IsPositionClear(Position,Radius,Mode,ARogueEnemy::IsFlyingKind(Kind));
        for(int32 Attempt=0;!bClear&&Attempt<20;++Attempt)
        {
            const double Angle=2.*PI*Slot/5.+(Attempt%5-2)*.18;
            Position=SparkToLocal(Record.LogicalPosition)+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(220.+(Attempt/5)*80.);
            bClear=ARogueArena::IsPositionClear(Position,Radius,Mode,ARogueEnemy::IsFlyingKind(Kind))&&
                Mode->PowerScrolls->IsGroundSegmentClear(SparkToLocal(Record.LogicalPosition),Position);
        }
        if(!bClear)continue;
        Enemy=Mode->SpawnDivineSparkGuard(Kind,Position);
        if(!Enemy)continue; // Reserved population/terrain failures remain pending.
        if(Guard.bSpawned)
        {
            Enemy->MaxHealth=Guard.MaxHealth;Enemy->Health=FMath::Max(.1f,Guard.Health);
            Enemy->MaxShield=Guard.MaxShield;Enemy->Shield=Guard.Shield;
        }
        else
        {
            Guard.HomeLogicalPosition=SparkToLogical(Position);
            Guard.Health=Enemy->Health;Guard.MaxHealth=Enemy->MaxHealth;
            Guard.Shield=Enemy->Shield;Guard.MaxShield=Enemy->MaxShield;
        }
        Enemy->DivineSparkGuardHome=SparkToLocal(Guard.HomeLogicalPosition);
        Guard.Actor=Enemy;Guard.bSpawned=true;Guard.LogicalPosition=SparkToLogical(Position);
    }
}
void URogueDivinity::RefreshDivineSparkPresentation()
{SparkRefreshCountdown=0.f;TickDivineSpark(0.f);}
void URogueDivinity::TickDivineSpark(float Dt)
{
    if(!Mode||!Mode->Hero||!Mode->GetWorld()||Mode->bInSanctuary||!bDivineSparkStarted)return;
    RefreshDivineSparkAvailability();
    SparkRefreshCountdown-=FMath::Max(0.f,Dt);if(SparkRefreshCountdown>0.f)return;SparkRefreshCountdown=.2f;
    for(int32 Index=0;Index<DivineSparkRecords.Num();++Index)
    {
        auto& Record=DivineSparkRecords[Index];if(Record.bCollected||!PlaceDivineSpark(Index))continue;
        const FVector Position=SparkToLocal(Record.LogicalPosition);
        const double Distance=FVector::DistSquared2D(Position,Mode->Hero->GetActorLocation());
        TickDivineSparkGuards(Index,Distance<=FMath::Square(2200.f));
        if(auto* Actor=GetDivineSparkActor(Index))
        {if(Distance>FMath::Square(2100.f)){Actor->Destroy();Record.Actor.Reset();}else continue;}
        if(Distance>FMath::Square(1900.f)||!ARogueArena::IsPositionClear(Position,30.f,Mode))continue;
        if(auto* Actor=Mode->GetWorld()->SpawnActor<ARoguePickup>(Position,FRotator::ZeroRotator))
        {Actor->InitializeDivineSpark(Record.Id);Record.Actor=Actor;Actor->SetDivineSparkShielded(!CanCollectDivineSpark(Record.Id));}
    }
}
bool URogueDivinity::CollectDivineSpark(int64 Id,ARoguePickup* Collector)
{
    const int32 Index=DivineSparkRecords.IndexOfByPredicate([Id](const FDivineSparkRecord& Record){return Record.Id==Id;});
    if(!Mode||!Mode->Hero||Mode->bInSanctuary||Mode->bVictoryPending||Mode->bRunOverviewOpen||Mode->Phase!=ERoguePhase::Playing||
        !CanCollectDivineSpark(Id)||!IsValid(Collector)||
        Collector!=GetDivineSparkActor(Index)||Collector->Kind!=ERoguePickupKind::DivineSpark||
        Collector->DivineSparkRecordId!=Id||Collector->IsConsumed()||
        FVector::DistSquared2D(Collector->GetActorLocation(),Mode->Hero->GetActorLocation())>FMath::Square(58.f))return false;
    auto& Record=DivineSparkRecords[Index];Record.bCollected=true;++DivineSparkCount;Record.Actor.Reset();
    if(Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("divine_spark_collected"),FName(*FString::Printf(TEXT("DivineSpark.%lld"),Id)),DivineSparkCount);
    RefreshDivineSparkAvailability();
    // Open the mandatory choice in the pickup transaction, before another world
    // actor can tick or claim a second reward. A valid selection alone resumes.
    Mode->ToggleRunOverview();bEvolutionChoiceRequired=true;
    EvolutionNotices.Add(TEXT("Divine Spark collected. Choose an Evolution to continue."));
    if(EvolutionNotices.Num()==1)EvolutionNoticeRemaining=8.f;
    return true;
}
