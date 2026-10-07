#include "RoguePowerScrolls.h"
#include "RogueRunReport.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePickup.h"
#include "RogueWaterTerrain.h"
#include "RogueCausewayWorld.h"
#include "EngineUtils.h"

void URoguePowerScrolls::Initialize(ARogueGameMode* InMode)
{
    Mode=InMode;
    if(Mode&&Mode->GetWorld())for(TActorIterator<ARogueArena> It(Mode->GetWorld());It;++It){Arena=*It;break;}
}

void URoguePowerScrolls::Reset()
{
    for(FRecord& Record:Records)if(auto* Actor=Record.Actor.Get())Actor->Destroy();
    Records.Reset();RefreshCountdown=0.f;
    // IDs never repeat within the mode's lifetime, so old callbacks cannot claim a new run.
}

FVector URoguePowerScrolls::ToLogical(const FVector& Local) const
{
    return Local+EngineOriginOffset+(Arena?FVector(double(Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,
        double(Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0):FVector::ZeroVector);
}
FVector URoguePowerScrolls::ToLocal(const FVector& Logical) const{return Logical-ToLogical(FVector::ZeroVector);}
void URoguePowerScrolls::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{
    // Manual arena rebasing updates LogicalOrigin; genuine engine origin changes need this inverse offset.
    if(bWorldShift)EngineOriginOffset-=Offset;
}
URoguePowerScrolls::FRecord* URoguePowerScrolls::Find(int64 Id){return Records.FindByPredicate([Id](const FRecord& R){return R.Id==Id;});}
const URoguePowerScrolls::FRecord* URoguePowerScrolls::Find(int64 Id) const{return Records.FindByPredicate([Id](const FRecord& R){return R.Id==Id;});}

bool URoguePowerScrolls::IsGroundSegmentClear(FVector From,FVector To) const
{
    if(!Mode||From.ContainsNaN()||To.ContainsNaN()||!ARogueArena::IsWaterPathClear(From,To,GroundRadius,Mode))return false;
    const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(From,To)/24.f));
    for(int32 I=0;I<=Steps;++I)
        if(!ARogueArena::IsPositionClear(FMath::Lerp(From,To,double(I)/Steps),GroundRadius,Mode))return false;
    return true;
}

void URoguePowerScrolls::StartRun()
{
    Reset();
    // A new descent rebuilds the procedural arena around local zero. Its ledger
    // starts a new logical coordinate frame even after an earlier engine shift.
    EngineOriginOffset=FVector::ZeroVector;
    if(!Mode||!Mode->Hero||Mode->bInSanctuary)return;
    // Each chunk permanently reserves its central walkways; horizontal routes include the
    // authored bridge at every river. These lanes remain clear before their terrain is loaded.
    const FVector Directions[]={FVector(1,0,0),FVector(0,1,0),FVector(-1,0,0),FVector(0,-1,0)};
    const uint32 Seed=ARogueArena::ChunkSeed(FIntPoint::ZeroValue,Mode->RunSeed^0x52c611);
    const int32 FirstDirection=Seed%4;
    const int32 SecondDirection=(FirstDirection+1+int32((Seed>>3)%2))%4;
    const FVector SpawnLogical=ToLogical(Mode->Hero->GetActorLocation());
    const FVector LaneOrigin(FMath::RoundToDouble(SpawnLogical.X/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,
        FMath::RoundToDouble(SpawnLogical.Y/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,0);
    for(int32 Index=0;Index<RewardCount;++Index)
    {
        FRecord& Record=Records.AddDefaulted_GetRef();Record.Id=NextId++;
        if(Index>=ExplorationCount)continue;
        Record.bExploration=true;Record.State=ERoguePowerScrollState::Available;
        const FVector Direction=Mode->IsMourningCauseway()?FVector(Index==0?-1:1,0,0):Directions[Index==0?FirstDirection:SecondDirection];
        const int32 Chunks=Mode->IsMourningCauseway()?RogueCausewayWorld::ExplorationScrollChunks:Index==0?8:10;
        Record.LogicalRoute.Add(SpawnLogical);
        if(!SpawnLogical.Equals(LaneOrigin,.01))Record.LogicalRoute.Add(LaneOrigin);
        for(int32 Step=1;Step<=Chunks;++Step)Record.LogicalRoute.Add(LaneOrigin+Direction*(Step*ARogueArena::ChunkSize));
        Record.LogicalPosition=Record.LogicalRoute.Last();
        for(int32 Step=1;Step<Record.LogicalRoute.Num();++Step)
            ensureMsgf(IsGroundSegmentClear(ToLocal(Record.LogicalRoute[Step-1]),ToLocal(Record.LogicalRoute[Step])),
                TEXT("Power Scroll exploration route must remain walkable: reward %lld, segment %d"),Record.Id,Step);
    }
    RefreshPresentation();
}

int64 URoguePowerScrolls::GetExplorationRewardId(int32 Index) const{return Index>=0&&Index<ExplorationCount&&Records.IsValidIndex(Index)?Records[Index].Id:0;}
int64 URoguePowerScrolls::GetEncounterRewardId(int32 Index) const{return Index>=0&&Index<EncounterCount&&Records.IsValidIndex(Index+ExplorationCount)?Records[Index+ExplorationCount].Id:0;}
bool URoguePowerScrolls::IsEncounterDefeated(int32 Index) const
{const auto* Record=Find(GetEncounterRewardId(Index));return Record&&Record->bEncounterDefeated;}
int32 URoguePowerScrolls::GetDefeatedEncounterCount() const
{int32 Count=0;for(const FRecord& Record:Records)Count+=Record.bEncounterDefeated?1:0;return Count;}

bool URoguePowerScrolls::AwardEncounterReward(int32 Index,const FVector& DeathPosition)
{
    FRecord* Record=Find(GetEncounterRewardId(Index));
    if(!Record||DeathPosition.ContainsNaN()||!Mode||Mode->bInSanctuary)return false;
    if(Record->bEncounterDefeated)return true; // A repeated death notification never resets position or consumption.
    Record->bEncounterDefeated=true;Record->State=ERoguePowerScrollState::PendingDrop;
    if(Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("power_scroll_encounter_defeated"),FName(*FString::Printf(TEXT("PowerScroll.%lld"),Record->Id)),Index);
    Record->LogicalPosition=ToLogical(DeathPosition);Record->LogicalPosition.Z=0;
    PlaceEncounterDrop(*Record);RefreshCountdown=0.f;
    return true;
}

bool URoguePowerScrolls::ConnectsToOpenLane(FVector Position) const
{
    // First try a direct, checked route to the nearby permanent walkway. Most drops need
    // only one segment. A bounded flood search handles props and river-bank approaches.
    const FVector Logical=ToLogical(Position);
    if(Mode&&Mode->IsMourningCauseway())return IsGroundSegmentClear(Position,ToLocal(FVector(Logical.X,0,0)));
    const FVector Center=ToLocal(FVector(FMath::RoundToDouble(Logical.X/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,
        FMath::RoundToDouble(Logical.Y/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,0));
    const FVector Goals[]={FVector(Center.X,Position.Y,0),FVector(Position.X,Center.Y,0),Center};
    for(const FVector& Goal:Goals)
        if(IsGroundSegmentClear(Position,Goal)&&IsGroundSegmentClear(Goal,Center))return true;
    constexpr float Cell=80.f;
    constexpr int32 Limit=12;
    TArray<FIntPoint> Queue;Queue.Reserve(625);Queue.Add(FIntPoint::ZeroValue);
    TSet<FIntPoint> Seen;Seen.Add(FIntPoint::ZeroValue);
    const FIntPoint Steps[]={FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)};
    for(int32 Head=0;Head<Queue.Num();++Head)
    {
        const FIntPoint Key=Queue[Head];const FVector Current=Position+FVector(Key.X*Cell,Key.Y*Cell,0);
        const FVector L=ToLogical(Current);
        const FVector C=ToLocal(FVector(FMath::RoundToDouble(L.X/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,
            FMath::RoundToDouble(L.Y/ARogueArena::ChunkSize)*ARogueArena::ChunkSize,0));
        if((FMath::Abs(Current.X-C.X)<Cell||FMath::Abs(Current.Y-C.Y)<Cell)&&IsGroundSegmentClear(Current,C))return true;
        for(const FIntPoint& Step:Steps)
        {
            const FIntPoint Next=Key+Step;
            if(FMath::Abs(Next.X)>Limit||FMath::Abs(Next.Y)>Limit||Seen.Contains(Next))continue;
            if(IsGroundSegmentClear(Current,Position+FVector(Next.X*Cell,Next.Y*Cell,0)))
            {Seen.Add(Next);Queue.Add(Next);}
        }
    }
    return false;
}

bool URoguePowerScrolls::PlaceEncounterDrop(FRecord& Record)
{
    if(Record.State!=ERoguePowerScrollState::PendingDrop||!Mode||!Mode->Hero)return false;
    const FVector Death=ToLocal(Record.LogicalPosition);
    // Unloaded distant scenery is not sufficient evidence of safe ground. Keep the reward
    // and its direction until the player approaches and its real terrain is available.
    if(FVector::DistSquared2D(Death,Mode->Hero->GetActorLocation())>FMath::Square(2500.f))return false;
    const FVector LogicalGround=Mode->IsMourningCauseway()?RogueCausewayWorld::ClampToWalkable(Record.LogicalPosition,GroundRadius):Mode->IsAshenDunes()?Record.LogicalPosition:RogueWaterTerrain::NearestLand(Record.LogicalPosition,GroundRadius,Arena?Arena->DecorationSeed:714);
    const FVector Ground=ToLocal(LogicalGround);
    for(int32 Ring=0;Ring<=8;++Ring)for(int32 Step=0;Step<(Ring==0?1:16);++Step)
    {
        const float Angle=Step*UE_TWO_PI/16.f;
        const FVector Candidate=Ground+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(Ring*48.f);
        if(!ARogueArena::IsPositionClear(Candidate,GroundRadius,Mode)||!ConnectsToOpenLane(Candidate))continue;
        Record.LogicalPosition=ToLogical(Candidate);Record.State=ERoguePowerScrollState::Available;return true;
    }
    return false; // Retried; defeat and reward budget remain recorded.
}

void URoguePowerScrolls::Tick(float DeltaSeconds)
{
    if(!Mode||Mode->Phase!=ERoguePhase::Playing||Mode->bInSanctuary)return;
    RefreshCountdown-=FMath::Max(0.f,DeltaSeconds);
    if(RefreshCountdown<=0.f){RefreshPresentation();RefreshCountdown=.18f;}
}

void URoguePowerScrolls::RefreshPresentation()
{
    if(!Mode||!Mode->Hero||!Mode->GetWorld()||Mode->bInSanctuary)return;
    const FVector HeroPosition=Mode->Hero->GetActorLocation();
    for(FRecord& Record:Records)
    {
        if(Record.State==ERoguePowerScrollState::PendingDrop)PlaceEncounterDrop(Record);
        ARoguePickup* Actor=GetActor(Record.Id);
        const double Distance=FVector::DistSquared2D(ToLocal(Record.LogicalPosition),HeroPosition);
        if(Record.bAwaitingDeparture&&Distance>FMath::Square(100.f))Record.bAwaitingDeparture=false;
        const bool bShow=Record.State==ERoguePowerScrollState::Available;
        if(Actor&&(!bShow||Distance>FMath::Square(2100.f)))
        {Actor->Destroy();Record.Actor.Reset();Actor=nullptr;}
        if(!bShow||Actor||Distance>FMath::Square(1900.f))continue;
        const FVector Position=ToLocal(Record.LogicalPosition);
        if(!ARogueArena::IsPositionClear(Position,GroundRadius,Mode))continue;
        if(auto* Pickup=Mode->GetWorld()->SpawnActor<ARoguePickup>(Position,FRotator::ZeroRotator))
        {Pickup->InitializePowerScroll(Record.Id);Pickup->SetActorLocation(Position);Record.Actor=Pickup;}
    }
}

bool URoguePowerScrolls::Reserve(int64 Id,ARoguePickup* Collector)
{
    FRecord* Record=Find(Id);
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||Mode->bInSanctuary||Mode->bVictoryPending||
        !Record||Record->State!=ERoguePowerScrollState::Available||Record->bAwaitingDeparture)return false;
    if(!Collector)Collector=GetActor(Id);
    if(!IsValid(Collector)||Collector->IsActorBeingDestroyed()||Collector->IsConsumed()||Record->Actor.Get()!=Collector||
        Collector->Kind!=ERoguePickupKind::PowerScroll||Collector->PowerScrollRecordId!=Id||
        FVector::DistSquared2D(Collector->GetActorLocation(),Mode->Hero->GetActorLocation())>FMath::Square(CollectionDistance))return false;
    // At most one draft may reserve a reward, even when two drops overlap.
    for(const FRecord& Other:Records)if(Other.State==ERoguePowerScrollState::Reserved)return false;
    Record->State=ERoguePowerScrollState::Reserved;Collector->SetActorHiddenInGame(true);
    if(Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("power_scroll_opened"),FName(*FString::Printf(TEXT("PowerScroll.%lld"),Id)));
    return true;
}
bool URoguePowerScrolls::Commit(int64 Id)
{
    FRecord* Record=Find(Id);if(!Record||Record->State!=ERoguePowerScrollState::Reserved)return false;
    Record->State=ERoguePowerScrollState::Consumed;
    if(Mode&&Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("power_scroll_collected"),FName(*FString::Printf(TEXT("PowerScroll.%lld"),Id)),GetCollectedCount());
    if(auto* Actor=Record->Actor.Get()){Actor->bConsumed=true;Actor->Destroy();}
    Record->Actor.Reset();return true;
}
bool URoguePowerScrolls::Cancel(int64 Id)
{
    FRecord* Record=Find(Id);if(!Record||Record->State!=ERoguePowerScrollState::Reserved)return false;
    Record->State=ERoguePowerScrollState::Available;Record->bAwaitingDeparture=true;
    if(Mode&&Mode->RunReport)Mode->RunReport->RecordMilestone(TEXT("power_scroll_cancelled"),FName(*FString::Printf(TEXT("PowerScroll.%lld"),Id)));
    if(auto* Actor=Record->Actor.Get())Actor->SetActorHiddenInGame(false);
    RefreshCountdown=0.f;return true;
}
bool URoguePowerScrolls::IsReserved(int64 Id) const{const auto* R=Find(Id);return R&&R->State==ERoguePowerScrollState::Reserved;}
bool URoguePowerScrolls::IsConsumed(int64 Id) const{const auto* R=Find(Id);return R&&R->State==ERoguePowerScrollState::Consumed;}
bool URoguePowerScrolls::IsAvailable(int64 Id) const{const auto* R=Find(Id);return R&&R->State==ERoguePowerScrollState::Available;}
int32 URoguePowerScrolls::GetCollectedCount() const{int32 Count=0;for(const FRecord& R:Records)Count+=R.State==ERoguePowerScrollState::Consumed?1:0;return Count;}
int32 URoguePowerScrolls::GetRemainingOpportunityCount() const{return Records.Num()-GetCollectedCount();}
int32 URoguePowerScrolls::GetActiveActorCount() const{int32 Count=0;for(const FRecord& R:Records)Count+=GetActor(R.Id)?1:0;return Count;}
ARoguePickup* URoguePowerScrolls::GetActor(int64 Id) const
{const auto* R=Find(Id);auto* Actor=R?R->Actor.Get():nullptr;return IsValid(Actor)&&!Actor->IsActorBeingDestroyed()?Actor:nullptr;}
FVector URoguePowerScrolls::GetLogicalPosition(int64 Id) const{const auto* R=Find(Id);return R?R->LogicalPosition:FVector::ZeroVector;}
FVector URoguePowerScrolls::GetLocalPosition(int64 Id) const{return ToLocal(GetLogicalPosition(Id));}
void URoguePowerScrolls::GetMarkers(TArray<FRoguePowerScrollMarker>& Out) const
{
    Out.Reset();
    for(const FRecord& R:Records)
        if(R.State==ERoguePowerScrollState::Available||R.State==ERoguePowerScrollState::PendingDrop||R.State==ERoguePowerScrollState::Reserved)
            Out.Add({R.Id,ToLocal(R.LogicalPosition),R.bExploration});
}
bool URoguePowerScrolls::GetExplorationRoute(int32 Index,TArray<FVector>& OutLocalPoints) const
{
    OutLocalPoints.Reset();const FRecord* R=Find(GetExplorationRewardId(Index));if(!R)return false;
    for(const FVector& P:R->LogicalRoute)OutLocalPoints.Add(ToLocal(P));return true;
}
