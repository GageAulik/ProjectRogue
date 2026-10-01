#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RoguePickup.h"
#include "RoguePowerScrolls.h"
#include "RogueExpedition.h"
#include "RogueMaps.h"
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
void URogueDivinity::RecordEvolutionImprovement(FName Id,int32 OldRank)
{
    // Called only after AcquireChoice validated and committed a meaningful purchase.
    // Acquiring a parent is the starting point, never its first improvement.
    if(GetCategory(Id)==ERoguePowerCategory::Power&&OldRank<=0)return;
    const FName Parent=ResolveEvolutionParent(Id);if(Parent.IsNone())return;
    int32& Count=EvolutionImprovements.FindOrAdd(Parent);
    if(Count>=3)return;
    if(++Count!=3)return;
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
    if(Mode->Hero)Mode->Hero->RefreshStats();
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
    if(auto* Actor=DivineSparkActor.Get())Actor->Destroy();
    DivineSparkActor.Reset();SparkArena.Reset();EvolutionImprovements.Reset();ChosenAscensions.Reset();
    PowerCadenceInvestment.Reset();PowerCadenceImprovements.Reset();TriggerCadenceCredit.Reset();
    EvolutionNotices.Reset();EvolutionNoticeRemaining=0.f;DivineSparkCount=0;DivineSparkRewardId=0;
    bDivineSparkStarted=bDivineSparkPlaced=bDivineSparkCollected=false;SparkRefreshCountdown=0.f;
    SparkLogicalRoute.Reset();SparkLogicalPosition=SparkSpawnLogical=SparkEngineOffset=FVector::ZeroVector;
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
    bDivineSparkStarted=true;DivineSparkRewardId=NextDivineSparkRewardId++;
    SparkSpawnLogical=SparkToLogical(Mode->Hero->GetActorLocation());
    PlaceDivineSpark();TickDivineSpark(0.f);
}
bool URogueDivinity::PlaceDivineSpark()
{
    if(bDivineSparkPlaced)return true;
    if(!Mode||!Mode->PowerScrolls||!bDivineSparkStarted)return false;
    const FVector Origin(FMath::RoundToDouble(SparkSpawnLogical.X/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,
        FMath::RoundToDouble(SparkSpawnLogical.Y/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,0);
    const FVector Directions[]={FVector(1,0,0),FVector(0,1,0),FVector(-1,0,0),FVector(0,-1,0)};
    const int32 First=ARogueArena::ChunkSeed(FIntPoint::ZeroValue,Mode->RunSeed^0x391ae4)%4;
    for(int32 Pass=0;Pass<2;++Pass)for(int32 I=0;I<4;++I)for(int32 Distance=7;Distance<=11;++Distance)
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
        SparkLogicalPosition=Destination;SparkLogicalRoute=MoveTemp(Route);bDivineSparkPlaced=true;return true;
    }
    return false;
}
ARoguePickup* URogueDivinity::GetDivineSparkActor() const
{auto* Actor=DivineSparkActor.Get();return IsValid(Actor)&&!Actor->IsActorBeingDestroyed()?Actor:nullptr;}
bool URogueDivinity::GetDivineSparkMarker(FVector& Out) const
{
    if(!Mode||Mode->bInSanctuary||!bDivineSparkPlaced||bDivineSparkCollected)return false;
    Out=SparkToLocal(SparkLogicalPosition);return true;
}
bool URogueDivinity::GetDivineSparkRoute(TArray<FVector>& Out) const
{
    Out.Reset();if(!bDivineSparkPlaced)return false;
    for(const FVector& P:SparkLogicalRoute)Out.Add(SparkToLocal(P));return true;
}
void URogueDivinity::TickDivineSpark(float Dt)
{
    if(!Mode||!Mode->Hero||!Mode->GetWorld()||Mode->bInSanctuary||!bDivineSparkStarted||bDivineSparkCollected)return;
    SparkRefreshCountdown-=FMath::Max(0.f,Dt);if(SparkRefreshCountdown>0.f)return;SparkRefreshCountdown=.2f;
    if(!PlaceDivineSpark())return;
    const FVector Position=SparkToLocal(SparkLogicalPosition);
    const double Distance=FVector::DistSquared2D(Position,Mode->Hero->GetActorLocation());
    if(auto* Actor=GetDivineSparkActor())
    {if(Distance>FMath::Square(2100.f)){Actor->Destroy();DivineSparkActor.Reset();}else return;}
    if(Distance>FMath::Square(1900.f)||!ARogueArena::IsPositionClear(Position,30.f,Mode))return;
    if(auto* Actor=Mode->GetWorld()->SpawnActor<ARoguePickup>(Position,FRotator::ZeroRotator))
    {Actor->InitializeDivineSpark(DivineSparkRewardId);DivineSparkActor=Actor;}
}
bool URogueDivinity::CollectDivineSpark(int64 Id,ARoguePickup* Collector)
{
    if(!Mode||!Mode->Hero||Mode->bInSanctuary||Mode->bVictoryPending||Mode->Phase!=ERoguePhase::Playing||
        !bDivineSparkPlaced||bDivineSparkCollected||Id!=DivineSparkRewardId||!IsValid(Collector)||
        Collector!=GetDivineSparkActor()||Collector->Kind!=ERoguePickupKind::DivineSpark||
        Collector->DivineSparkRecordId!=Id||Collector->IsConsumed()||
        FVector::DistSquared2D(Collector->GetActorLocation(),Mode->Hero->GetActorLocation())>FMath::Square(58.f))return false;
    bDivineSparkCollected=true;++DivineSparkCount;DivineSparkActor.Reset();
    EvolutionNotices.Add(GetEligibleEvolutionPowers().IsEmpty()?
        TEXT("Divine Spark collected. Upgrade a power three times to evolve it."):
        TEXT("Divine Spark collected. Open your Powers to choose an Evolution."));
    if(EvolutionNotices.Num()==1)EvolutionNoticeRemaining=8.f;
    return true;
}
