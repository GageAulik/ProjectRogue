#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueEnemy.h"

URogueSummonDirector::URogueSummonDirector()
{
    PrimaryComponentTick.bCanEverTick = true;
}

ARogueGameMode* URogueSummonDirector::GetMode() const { return Cast<ARogueGameMode>(GetOwner()); }

int32 URogueSummonDirector::GetCapacity() const
{
    const ARogueGameMode* Mode = GetMode();
    return FMath::Clamp(BaseCapacity + (Mode && Mode->Hero ? Mode->Hero->Stats.SummonCapacityBonus : 0), 0, 24);
}

void URogueSummonDirector::SetBaseCapacity(int32 Capacity) { BaseCapacity = FMath::Clamp(Capacity, 0, 24); }

int32 URogueSummonDirector::GetWolfLimit() const
{
    const ARogueGameMode* M=GetMode();const int32 Limit=M&&M->Hero?M->Hero->Stats.WolfLimitOverride:-1;
    return Limit<0?GetCapacity():FMath::Clamp(Limit,0,GetCapacity());
}
bool URogueSummonDirector::ReserveNavigationUpdate()
{if(NavigationBudget<=0) return false;--NavigationBudget;return true;}

bool URogueSummonDirector::FindClearFormationPosition(int32 Slot,const ARogueSummon* Ignore,FVector& OutPosition) const
{
    const ARogueGameMode* M=GetMode();if(!M||!M->Hero) return false;
    for(int32 Attempt=0;Attempt<24;++Attempt)
    {
        const FVector P=M->Hero->GetActorLocation()+FVector(105.f+(Attempt/8)*55.f,0,0).RotateAngleAxis(Slot*137.5f+Attempt*45.f,FVector::UpVector);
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
    FRogueSummonSnapshot Snapshot; Snapshot.Capacity = GetCapacity(); Snapshot.PoolCount = Pool.Num();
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
    return Snapshot;
}

void URogueSummonDirector::Maintain(FName SourceId, const FRogueSummonRequest& Request, int32 DesiredCount)
{
    if (SourceId.IsNone()) return;
    if (DesiredCount <= 0) { RemoveFormation(SourceId); return; }
    FFormation& Formation = Formations.FindOrAdd(SourceId);
    Formation.Request = Request; Formation.Request.SourceId = SourceId;
    Formation.DesiredCount = FMath::Clamp(DesiredCount, 0, 24);
}

void URogueSummonDirector::RemoveFormation(FName SourceId)
{
    Formations.Remove(SourceId);
    for (ARogueSummon* Ally : Pool) if (IsValid(Ally) && Ally->GetSourceId() == SourceId) Ally->Deactivate();
}

ARogueSummon* URogueSummonDirector::SpawnOne(const FRogueSummonRequest& Request)
{
    ARogueGameMode* Mode = GetMode();
    if (!Mode || !Mode->Hero || Mode->Phase != ERoguePhase::Playing || GetSnapshot().ActiveCount >= GetCapacity()) return nullptr;
    if(Request.Kind==ERogueSummonKind::AlphaWolf&&GetSnapshot().Wolves>=GetWolfLimit()) return nullptr;
    ARogueSummon* Ally = nullptr;
    int32 Slot = 0;
    for (; Slot < Pool.Num(); ++Slot) if (IsValid(Pool[Slot]) && Pool[Slot]->IsAvailable()) { Ally = Pool[Slot]; break; }
    if (!Ally)
    {
        if (Pool.Num() >= 24) return nullptr;
        Ally = GetWorld()->SpawnActor<ARogueSummon>();
        if (!Ally) return nullptr;
        Slot = Pool.Add(Ally);
    }
    FVector Desired;
    if(Request.Kind==ERogueSummonKind::Ghost)
        Desired=Mode->Hero->GetActorLocation()+FVector(100.f,0,0).RotateAngleAxis(Slot*137.5f,FVector::UpVector);
    else if(!FindClearFormationPosition(Slot,Ally,Desired)) {Ally->Deactivate();return nullptr;}
    Ally->SetActorLocation(Desired);
    Ally->Activate(Request, Mode, Slot);
    return Ally;
}

int32 URogueSummonDirector::SummonBurst(const FRogueSummonRequest& Request, int32 Count)
{
    int32 Added = 0;
    for (int32 Index = 0; Index < FMath::Clamp(Count, 0, 24); ++Index)
        if (SpawnOne(Request)) ++Added; else break;
    return Added;
}

void URogueSummonDirector::Reset()
{
    Formations.Reset(); ReplenishRemaining = 0.f;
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

void URogueSummonDirector::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    const ARogueGameMode* Mode = GetMode();
    if (!Mode || Mode->Phase != ERoguePhase::Playing) return;
    NavigationBudget=2;
    ReplenishRemaining -= DeltaTime;
    if (ReplenishRemaining > 0.f) return;
    ReplenishRemaining = .8f;
    for (ARogueSummon* Ally : Pool)
    {
        if (!IsValid(Ally) || !Ally->IsActive()) continue;
        if (const FFormation* Formation = Formations.Find(Ally->GetSourceId())) Ally->RefreshStats(Formation->Request);
        else Ally->RefreshStats(Ally->GetBaseRequest());
    }
    // Reserve a round-robin share for each maintained formation, including a newly learned
    // school. Reclaim only excess members so an older full army cannot block new formations.
    TArray<FName> Sources; Formations.GetKeys(Sources); Sources.Sort(FNameLexicalLess());
    TMap<FName,int32> Quotas;
    int32 BurstCount = 0;
    for (const ARogueSummon* Ally : Pool)
        if (IsValid(Ally) && Ally->IsActive() && !Formations.Contains(Ally->GetSourceId())) ++BurstCount;
    int32 Available = FMath::Max(0, GetCapacity() - BurstCount);
    int32 WolfQuota=0;
    for(const ARogueSummon* Ally:Pool) if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf&&!Formations.Contains(Ally->GetSourceId())) ++WolfQuota;
    for (int32 Pass = 0; Pass < 24 && Available > 0; ++Pass)
    {
        bool bAssigned = false;
        for (FName Source : Sources)
            if (Available > 0 && Quotas.FindOrAdd(Source) < Formations[Source].DesiredCount &&
                (Formations[Source].Request.Kind!=ERogueSummonKind::AlphaWolf||WolfQuota<GetWolfLimit()))
            { ++Quotas[Source]; --Available; bAssigned = true;if(Formations[Source].Request.Kind==ERogueSummonKind::AlphaWolf) ++WolfQuota; }
        if (!bAssigned) break;
    }
    TMap<FName,int32> Current;
    for (ARogueSummon* Ally : Pool)
    {
        if (!IsValid(Ally) || !Ally->IsActive()) continue;
        const FName Source = Ally->GetSourceId();
        if (Formations.Contains(Source) && ++Current.FindOrAdd(Source) > Quotas.FindRef(Source)) Ally->Deactivate();
    }
    // Capacity also remains a hard bound when temporary capacity bonuses expire.
    int32 Excess = GetSnapshot().ActiveCount - GetCapacity();
    for (int32 Index = Pool.Num()-1; Index >= 0 && Excess > 0; --Index)
        if (IsValid(Pool[Index]) && Pool[Index]->IsActive()) { Pool[Index]->Deactivate(); --Excess; }
    int32 ExcessWolves=GetSnapshot().Wolves-GetWolfLimit();
    for(int32 Index=Pool.Num()-1;Index>=0&&ExcessWolves>0;--Index)
        if(IsValid(Pool[Index])&&Pool[Index]->IsActive()&&Pool[Index]->GetKind()==ERogueSummonKind::AlphaWolf) {Pool[Index]->Deactivate();--ExcessWolves;}
    for (int32 Pass = 0; Pass < 24; ++Pass)
    {
        bool bAdded = false;
        for (const FName Source : Sources)
        {
            int32 Count = 0;
            for (const ARogueSummon* Ally : Pool)
                if (IsValid(Ally) && Ally->IsActive() && Ally->GetSourceId() == Source) ++Count;
            if (Count < Quotas.FindRef(Source) && SpawnOne(Formations[Source].Request)) bAdded = true;
        }
        if (!bAdded) break;
    }
    // The first living pack member is the visible Alpha. Leadership transfers on
    // death/reclamation without creating another actor or a hidden damage bonus.
    bool bLeaderAssigned=false;
    for(ARogueSummon* Ally:Pool)
        if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf)
        { Ally->SetPackLeader(!bLeaderAssigned); bLeaderAssigned=true; }
}
