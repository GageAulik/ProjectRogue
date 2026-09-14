#include "RogueObolLedger.h"
#include "RogueArena.h"
#include "RogueAudio.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePickup.h"
#include "EngineUtils.h"

void URogueObolLedger::Initialize(ARogueGameMode* InMode)
{
    Mode=InMode;
    if(Mode && Mode->GetWorld()) for(TActorIterator<ARogueArena> It(Mode->GetWorld());It;++It){Arena=*It;break;}
}

void URogueObolLedger::Reset()
{
    for(auto& Pair:Records)if(auto* Actor=Pair.Value.Actor.Get())Actor->Destroy();
    Records.Reset();Cells.Reset();RefreshCountdown=0.f;
    // IDs never repeat while the ledger lives: a stale pickup cannot claim a later run's coin.
}

FVector URogueObolLedger::ToLogical(const FVector& Local) const
{
    return Local+EngineOriginOffset+(Arena?FVector(double(Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,
        double(Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0):FVector::ZeroVector);
}
FVector URogueObolLedger::ToLocal(const FVector& Logical) const{return Logical-ToLogical(FVector::ZeroVector);}
FIntPoint URogueObolLedger::CellFor(const FVector& Position)
{
    return FIntPoint(FMath::FloorToInt(Position.X/CoalesceCellSize),FMath::FloorToInt(Position.Y/CoalesceCellSize));
}
void URogueObolLedger::RemoveCell(int64 Id,const FRecord& Record)
{
    const FIntPoint Cell=CellFor(Record.LogicalPosition);
    if(const int64* Existing=Cells.Find(Cell);Existing && *Existing==Id)Cells.Remove(Cell);
}
void URogueObolLedger::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{
    // Arena recentering adjusts LogicalOrigin itself after shifting actors. A genuine
    // engine origin change needs this separate inverse offset exactly once.
    if(bWorldShift)EngineOriginOffset-=Offset;
}

int64 URogueObolLedger::Spawn(const FVector& LocalPosition,int32 Amount)
{
    if(!Mode || Mode->Phase!=ERoguePhase::Playing || Amount<=0 || LocalPosition.ContainsNaN())return 0;
    const FVector Logical=ToLogical(LocalPosition);
    const FIntPoint Cell=CellFor(Logical);
    if(const int64* Existing=Cells.Find(Cell))
    {
        if(FRecord* Record=Records.Find(*Existing);Record && !Record->bAttracted &&
            (!Record->Actor.IsValid() || !Record->Actor->IsAttracted()) && int64(Record->Amount)+Amount<=MAX_int32)
        {
            Record->Amount+=Amount;
            if(auto* Actor=Record->Actor.Get())Actor->InitializeObols(Record->Amount);
            RefreshCountdown=0.f;
            return *Existing;
        }
    }
    const int64 Id=NextId++;
    FRecord Record;Record.LogicalPosition=Logical;Record.Amount=Amount;Record.bAttracted=Mode->bVictoryPending;
    Records.Add(Id,Record);Cells.Add(Cell,Id);RefreshCountdown=0.f;
    return Id;
}

bool URogueObolLedger::Collect(int64 Id,ARoguePickup* Collector)
{
    if(!Mode || !Mode->Hero || Mode->Phase!=ERoguePhase::Playing || !IsValid(Collector) || Collector->IsConsumed())return false;
    const FRecord* Record=Records.Find(Id);
    if(!Record || Record->Actor.Get()!=Collector || Collector->Kind!=ERoguePickupKind::Obol || Collector->ObolRecordId!=Id ||
        FVector::DistSquared2D(Collector->GetActorLocation(),Mode->Hero->GetActorLocation())>FMath::Square(CollectionDistance))return false;
    if(int64(Mode->RunObols)+Record->Amount>MAX_int32)return false;
    const int32 Amount=Record->Amount;
    RemoveCell(Id,*Record);Records.Remove(Id); // Claim before sound/callbacks; duplicate collection cannot credit twice.
    Mode->RunObols+=Amount;
    FRogueAudio::Play(Mode,TEXT("Loot"));
    return true;
}

int32 URogueObolLedger::AttractAll()
{
    int32 Count=0;
    for(auto& Pair:Records)
    {
        if(!Pair.Value.bAttracted)++Count;
        RemoveCell(Pair.Key,Pair.Value);Pair.Value.bAttracted=true;
        if(auto* Actor=Pair.Value.Actor.Get())Actor->AttractGlobally();
    }
    RefreshCountdown=0.f;return Count;
}

void URogueObolLedger::Tick(float DeltaSeconds)
{
    if(!Mode || Mode->Phase!=ERoguePhase::Playing)return;
    RefreshCountdown-=FMath::Max(0.f,DeltaSeconds);
    if(RefreshCountdown<=0.f){RefreshPresentation();RefreshCountdown=.12f;}
}

void URogueObolLedger::RefreshPresentation()
{
    if(!Mode || !Mode->Hero || Mode->Phase!=ERoguePhase::Playing || !Mode->GetWorld())return;
    const FVector HeroPosition=Mode->Hero->GetActorLocation();
    struct FCandidate{int64 Id;double Distance;bool bAttracted;bool bActive;};
    TArray<FCandidate> Candidates;
    for(auto& Pair:Records)
    {
        FRecord& Record=Pair.Value;
        ARoguePickup* Actor=Record.Actor.Get();
        if(IsValid(Actor) && !Actor->IsActorBeingDestroyed())
        {
            RemoveCell(Pair.Key,Record);
            Record.LogicalPosition=ToLogical(Actor->GetActorLocation());
            if(!Record.bAttracted && !Actor->IsAttracted())Cells.FindOrAdd(CellFor(Record.LogicalPosition))=Pair.Key;
        }
        else {Record.Actor.Reset();Actor=nullptr;}
        const double Distance=FVector::DistSquared2D(ToLocal(Record.LogicalPosition),HeroPosition);
        if(Actor && !Record.bAttracted && Distance>FMath::Square(1900.f))
        {Actor->Destroy();Record.Actor.Reset();Actor=nullptr;}
        if(Record.bAttracted || Actor || Distance<FMath::Square(1750.f))
            Candidates.Add({Pair.Key,Distance,Record.bAttracted,Actor!=nullptr});
    }
    Candidates.Sort([](const FCandidate& A,const FCandidate& B)
    {
        if(A.bAttracted!=B.bAttracted)return A.bAttracted;
        if(A.bAttracted && A.bActive!=B.bActive)return A.bActive;
        return A.Distance!=B.Distance?A.Distance<B.Distance:A.Id<B.Id;
    });
    const int32 Limit=FMath::Clamp(Mode->MaximumObolPickups,16,256);
    TSet<int64> Visible;
    for(int32 Index=0;Index<FMath::Min(Limit,Candidates.Num());++Index)Visible.Add(Candidates[Index].Id);
    for(auto& Pair:Records)if(!Visible.Contains(Pair.Key))
        if(auto* Actor=Pair.Value.Actor.Get()){Actor->Destroy();Pair.Value.Actor.Reset();}
    int32 Spawned=0;
    for(const FCandidate& Candidate:Candidates)
    {
        if(!Visible.Contains(Candidate.Id))continue;
        FRecord& Record=Records.FindChecked(Candidate.Id);
        if(Record.Actor.IsValid() || Spawned>=24)continue;
        FVector Position=ToLocal(Record.LogicalPosition);
        if(Record.bAttracted && Candidate.Distance>FMath::Square(900.f))
            Position=HeroPosition+(Position-HeroPosition).GetSafeNormal2D()*(670.f+float(Candidate.Id%7)*23.f);
        if(auto* Actor=Mode->GetWorld()->SpawnActor<ARoguePickup>(Position,FRotator::ZeroRotator))
        {
            Actor->InitializeObols(Record.Amount);Actor->ObolRecordId=Candidate.Id;Record.Actor=Actor;
            if(Record.bAttracted)Actor->AttractGlobally();
            ++Spawned;
        }
        // Failed presentation is retried. It never pays or destroys the logical award.
    }
}

int64 URogueObolLedger::GetOutstandingAmount() const
{
    int64 Total=0;for(const auto& Pair:Records)Total+=Pair.Value.Amount;return Total;
}
int32 URogueObolLedger::GetActiveActorCount() const
{
    int32 Count=0;for(const auto& Pair:Records)if(Pair.Value.Actor.IsValid() && !Pair.Value.Actor->IsActorBeingDestroyed())++Count;return Count;
}
ARoguePickup* URogueObolLedger::GetActor(int64 Id) const
{
    const FRecord* Record=Records.Find(Id);return Record?Record->Actor.Get():nullptr;
}
FVector URogueObolLedger::GetLogicalPosition(int64 Id) const
{
    const FRecord* Record=Records.Find(Id);return Record?Record->LogicalPosition:FVector::ZeroVector;
}
