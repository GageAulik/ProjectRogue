#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueEnemy.h"
#include "RogueSoulHarvest.h"

URogueSummonDirector::URogueSummonDirector()
{
    PrimaryComponentTick.bCanEverTick = true;
}

ARogueGameMode* URogueSummonDirector::GetMode() const { return Cast<ARogueGameMode>(GetOwner()); }

int32 URogueSummonDirector::GetCapacity() const
{
    int32 Active = 0;
    for (const ARogueSummon* Ally : Pool) if (IsValid(Ally) && Ally->IsActive()) ++Active;
    return Active;
}

void URogueSummonDirector::SetBaseCapacity(int32 Capacity)
{
    // Kept so old fixtures and saved integrations compile. Population is intentionally uncapped.
    (void)Capacity;
}

int32 URogueSummonDirector::GetWolfLimit() const
{
    return MAX_int32;
}
bool URogueSummonDirector::ReserveNavigationUpdate()
{if(NavigationBudget<=0) return false;--NavigationBudget;return true;}

FVector URogueSummonDirector::GetFormationHome(int32 Slot) const
{
    const ARogueGameMode* Mode = GetMode();
    if (!Mode || !Mode->Hero) return FVector::ZeroVector;
    // A sunflower layout keeps adding rings as the army grows instead of folding every
    // ally back into the old fixed set of positions. There is deliberately no last ring.
    const int32 Index = FMath::Max(0, Slot);
    const float Radius = 85.f + 42.f * FMath::Sqrt(static_cast<float>(Index));
    const float Angle = FMath::Fmod(static_cast<float>(Index) * 137.507764f, 360.f);
    return Mode->Hero->GetActorLocation() + FVector(Radius, 0.f, 0.f).RotateAngleAxis(Angle, FVector::UpVector);
}

bool URogueSummonDirector::FindClearFormationPosition(int32 Slot,const ARogueSummon* Ignore,FVector& OutPosition) const
{
    const ARogueGameMode* M=GetMode();if(!M||!M->Hero) return false;
    // A bounded amount of placement work is done per frame, but every retry advances
    // through the unbounded layout. Failure queues the summon; it never rejects it.
    const uint64 SearchStart = PlacementSearchSerial++;
    for(int32 Attempt=0;Attempt<64;++Attempt)
    {
        const uint64 Candidate64 = static_cast<uint64>(FMath::Max(0,Slot)) + SearchStart + static_cast<uint64>(Attempt) * 17ull;
        const int32 Candidate = static_cast<int32>(FMath::Min<uint64>(Candidate64,static_cast<uint64>(MAX_int32)));
        const float Radius = 85.f + 42.f * FMath::Sqrt(static_cast<float>(Candidate));
        const float Angle = FMath::Fmod(static_cast<float>(Candidate) * 137.507764f,360.f);
        const FVector P=M->Hero->GetActorLocation()+FVector(Radius,0,0).RotateAngleAxis(Angle,FVector::UpVector);
        if(!ARogueArena::ResolveMovement(P,P,24.f,this).Equals(P,.5f)) continue;
        bool Clear=true;
        for(const ARogueSummon* Ally:Pool) if(IsValid(Ally)&&Ally!=Ignore&&Ally->IsActive()&&FVector::DistSquared2D(P,Ally->GetActorLocation())<FMath::Square(44.f)) {Clear=false;break;}
        if(!Clear) continue;
        for(const ARogueEnemy* Enemy:M->Enemies) if(IsValid(Enemy)&&!Enemy->bDead&&FVector::DistSquared2D(P,Enemy->GetActorLocation())<FMath::Square(Enemy->CollisionRadius+46.f)) {Clear=false;break;}
        if(Clear) {OutPosition=P;return true;}
    }
    return false;
}

FRogueSummonSnapshot URogueSummonDirector::GetSnapshot() const
{
    FRogueSummonSnapshot Snapshot; Snapshot.PoolCount = Pool.Num();
    for (const ARogueSummon* Ally : Pool)
    {
        if (!IsValid(Ally) || !Ally->IsActive()) continue;
        ++Snapshot.ActiveCount;
        switch (Ally->GetKind())
        {
        case ERogueSummonKind::SkeletonWarrior: ++Snapshot.Warriors; break;
        case ERogueSummonKind::SkeletonArcher: ++Snapshot.Archers; break;
        case ERogueSummonKind::Ghost: ++Snapshot.Ghosts; break;
        case ERogueSummonKind::GraveCaptain: ++Snapshot.Captains; break;
        case ERogueSummonKind::AlphaWolf: ++Snapshot.Wolves; Snapshot.AlphaLeaders+=Ally->IsPackLeader()?1:0; break;
        }
    }
    // Deprecated compatibility field. It mirrors occupancy and is never used for admission.
    Snapshot.Capacity = Snapshot.ActiveCount;
    return Snapshot;
}

void URogueSummonDirector::Maintain(FName SourceId, const FRogueSummonRequest& Request, int32 DesiredCount)
{
    if (SourceId.IsNone()) return;
    if (DesiredCount <= 0) { RemoveFormation(SourceId); return; }
    FFormation& Formation = Formations.FindOrAdd(SourceId);
    Formation.Request = Request; Formation.Request.SourceId = SourceId;
    Formation.DesiredCount = DesiredCount;
}

void URogueSummonDirector::RemoveFormation(FName SourceId)
{
    if (FFormation* Formation = Formations.Find(SourceId))
        for (const TWeakObjectPtr<ARogueSummon>& Member : Formation->Members)
        {
            FormationMembers.Remove(Member);
            if (ARogueSummon* Ally = Member.Get()) Ally->Deactivate();
        }
    Formations.Remove(SourceId);
}

bool URogueSummonDirector::IsFormationMember(ARogueSummon* Ally) const
{
    return Ally&&FormationMembers.Contains(Ally);
}

ARogueSummon* URogueSummonDirector::SpawnOne(const FRogueSummonRequest& Request)
{
    ARogueGameMode* Mode = GetMode();
    if (!Mode || !Mode->Hero || Mode->Phase != ERoguePhase::Playing) return nullptr;
    ARogueSummon* Ally = nullptr;
    int32 Slot = INDEX_NONE;
    int32 InvalidSlot = INDEX_NONE;
    for (int32 Index=0; Index<Pool.Num(); ++Index)
    {
        if (!IsValid(Pool[Index])) { if(InvalidSlot==INDEX_NONE)InvalidSlot=Index; continue; }
        if (Pool[Index]->IsAvailable() && !IsFormationMember(Pool[Index])) { Ally=Pool[Index];Slot=Index;break; }
    }
    if (Slot==INDEX_NONE) Slot=InvalidSlot==INDEX_NONE?Pool.Num():InvalidSlot;
    FVector Desired;
    if(Request.Kind==ERogueSummonKind::Ghost) Desired=GetFormationHome(Slot);
    else if(!FindClearFormationPosition(Slot,Ally,Desired)) return nullptr;
    if (!Ally)
    {
        Ally = GetWorld()->SpawnActor<ARogueSummon>();
        if (!Ally) return nullptr;
        if(InvalidSlot==INDEX_NONE) Pool.Add(Ally); else Pool[InvalidSlot]=Ally;
    }
    Ally->SetActorLocation(Desired);
    Ally->Activate(Request, Mode, Slot);
    return Ally;
}

int32 URogueSummonDirector::SummonBurst(const FRogueSummonRequest& Request, int32 Count)
{
    ARogueGameMode* Mode=GetMode();
    if(Count<=0||!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return 0;
    FPendingBurst& Pending=PendingBursts.AddDefaulted_GetRef();Pending.Request=Request;Pending.Remaining=Count;
    // Small bursts remain responsive. Larger armies are staged without dropping bodies.
    DrainBurstQueue(8);
    return Count;
}

void URogueSummonDirector::Reset()
{
    Formations.Reset(); FormationMembers.Reset();PendingBursts.Reset(); ReplenishRemaining = 0.f;
    FormationSpawnCursor=BurstSpawnCursor=0;PlacementSearchSerial=0;
    for (ARogueSummon* Ally : Pool) if (IsValid(Ally)) Ally->Deactivate();
}

ARogueSummon* URogueSummonDirector::FindNearestAlly(const FVector& Position, float Range) const
{
    ARogueSummon* Best = nullptr; float BestDistance = FMath::Square(Range);
    for (ARogueSummon* Ally : Pool)
    {
        if (!IsValid(Ally) || !Ally->IsActive()) continue;
        const float Distance = FVector::DistSquared2D(Position, Ally->GetActorLocation());
        if (Distance < BestDistance) { BestDistance = Distance; Best = Ally; }
    }
    return Best;
}

void URogueSummonDirector::UpdateFormationLifecycle(float DeltaTime)
{
    for(auto& Pair:Formations)
    {
        FFormation& Formation=Pair.Value;
        for(float& Delay:Formation.ReformDelays)Delay=FMath::Max(0.f,Delay-DeltaTime);
        for(int32 Index=Formation.Members.Num()-1;Index>=0;--Index)
        {
            ARogueSummon* Member=Formation.Members[Index].Get();
            if(IsValid(Member)&&Member->IsActive())continue;
            FormationMembers.Remove(Formation.Members[Index]);
            Formation.Members.RemoveAtSwap(Index,1,EAllowShrinking::No);
            Formation.ReformDelays.Add(4.f);
        }
        int32 Total=Formation.Members.Num()+Formation.ReformDelays.Num();
        while(Total>Formation.DesiredCount&&!Formation.ReformDelays.IsEmpty())
        {Formation.ReformDelays.Pop(EAllowShrinking::No);--Total;}
        while(Total>Formation.DesiredCount&&!Formation.Members.IsEmpty())
        {
            const TWeakObjectPtr<ARogueSummon> Removed=Formation.Members.Pop(EAllowShrinking::No);
            FormationMembers.Remove(Removed);
            if(ARogueSummon* Member=Removed.Get())Member->Deactivate();
            --Total;
        }
        while(Total<Formation.DesiredCount){Formation.ReformDelays.Add(0.f);++Total;}
    }
}

void URogueSummonDirector::SpawnReadyFormationMembers(int32 SpawnBudget)
{
    if(SpawnBudget<=0||Formations.IsEmpty())return;
    TArray<FName> Sources;Formations.GetKeys(Sources);Sources.Sort(FNameLexicalLess());
    FormationSpawnCursor=FMath::Abs(FormationSpawnCursor)%Sources.Num();
    const int32 AttemptBudget=SpawnBudget+Sources.Num()*2;
    for(int32 Attempt=0;Attempt<AttemptBudget&&SpawnBudget>0;++Attempt)
    {
        const FName Source=Sources[FormationSpawnCursor++%Sources.Num()];
        FFormation* Formation=Formations.Find(Source);if(!Formation)continue;
        const int32 Ready=Formation->ReformDelays.IndexOfByPredicate([](float Delay){return Delay<=0.f;});
        if(Ready==INDEX_NONE)continue;
        if(ARogueSummon* Ally=SpawnOne(Formation->Request))
        {
            Formation->Members.Add(Ally);FormationMembers.Add(Ally);
            Formation->ReformDelays.RemoveAtSwap(Ready,1,EAllowShrinking::No);--SpawnBudget;
        }
    }
}

void URogueSummonDirector::DrainBurstQueue(int32 SpawnBudget)
{
    if(SpawnBudget<=0||PendingBursts.IsEmpty())return;
    BurstSpawnCursor=FMath::Abs(BurstSpawnCursor)%PendingBursts.Num();
    int32 Attempts=SpawnBudget+PendingBursts.Num()*2;
    while(SpawnBudget>0&&!PendingBursts.IsEmpty()&&Attempts-->0)
    {
        BurstSpawnCursor%=PendingBursts.Num();
        FPendingBurst& Pending=PendingBursts[BurstSpawnCursor];
        if(Pending.Remaining<=0)
        {PendingBursts.RemoveAt(BurstSpawnCursor,1,EAllowShrinking::No);continue;}
        FRogueSummonRequest Request=Pending.Request;
        const auto* Mode=GetMode();
        if(Request.SourceId==TEXT("SoulHarvest")&&Mode&&Mode->Divinity&&Mode->Divinity->GetRank(Request.SourceId)>0)
            Request=RogueSoulHarvest::Request(Mode->Divinity,Mode);
        if(SpawnOne(Request)){--Pending.Remaining;--SpawnBudget;}
        ++BurstSpawnCursor;
    }
    for(int32 Index=PendingBursts.Num()-1;Index>=0;--Index)
        if(PendingBursts[Index].Remaining<=0)
        {
            PendingBursts.RemoveAt(Index,1,EAllowShrinking::No);
            if(Index<BurstSpawnCursor)--BurstSpawnCursor;
        }
    if(PendingBursts.IsEmpty())BurstSpawnCursor=0;
}

void URogueSummonDirector::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    const ARogueGameMode* Mode = GetMode();
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    const int32 ActiveCount=GetCapacity();
    NavigationBudget=FMath::Max(2,FMath::DivideAndRoundUp(ActiveCount,24));
    UpdateFormationLifecycle(DeltaTime);
    ReplenishRemaining -= DeltaTime;
    if (ReplenishRemaining <= 0.f)
    {
        ReplenishRemaining = .8f;
        for(ARogueSummon* Ally:Pool)
            if(IsValid(Ally)&&Ally->IsActive()&&!IsFormationMember(Ally))
            {
                // Temporary harvested spirits are not maintained formations.
                // Rebuild their source-owned values instead of retaining the
                // purchase state baked into their original burst request.
                const bool Harvest=Ally->GetSourceId()==TEXT("SoulHarvest")&&Mode->Divinity&&Mode->Divinity->GetRank(TEXT("SoulHarvest"))>0;
                Ally->RefreshStats(Harvest?RogueSoulHarvest::Request(Mode->Divinity,Mode):Ally->GetBaseRequest());
            }
        for(auto& Pair:Formations)
            for(const TWeakObjectPtr<ARogueSummon>& Member:Pair.Value.Members)
                if(ARogueSummon* Ally=Member.Get();IsValid(Ally)&&Ally->IsActive())Ally->RefreshStats(Pair.Value.Request);
    }
    // Maintained sources and temporary bursts have independent per-frame budgets, so
    // neither can consume admission room or starve the other while a huge army deploys.
    SpawnReadyFormationMembers(8);
    DrainBurstQueue(8);
    // Packwarden's bonded pair owns the leader presentation when present. It
    // does not displace, strengthen or impose a limit on any additional wolves.
    ARogueSummon* Leader=nullptr;
    for(ARogueSummon* Ally:Pool)
        if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf&&Ally->GetSourceId()==TEXT("PackwardensBond"))
        {Leader=Ally;break;}
    if(!Leader)for(ARogueSummon* Ally:Pool)
        if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf)
        {Leader=Ally;break;}
    for(ARogueSummon* Ally:Pool)
        if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf)
            Ally->SetPackLeader(Ally==Leader);
}
