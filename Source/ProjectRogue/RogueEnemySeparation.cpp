#include "RogueEnemySeparation.h"
#include "RogueEnemy.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeExit.h"

namespace
{
void AddEnemySeparation(FVector& Separation,const ARogueEnemy* Self,FVector Position,const ARogueEnemy* Other)
{
    // Keep this arithmetic and validity rule identical to the original full scan.
    if(!IsValid(Other)||Other==Self||Other->bDead)return;
    FVector Away=Position-Other->GetActorLocation();
    const float RequiredDistance=Self->CollisionRadius+Other->CollisionRadius+8.f;
    const float SquaredDistance=Away.SizeSquared2D();
    if(SquaredDistance<RequiredDistance*RequiredDistance)
    {
        if(SquaredDistance<1.f)Away=FVector(1,0,0).RotateAngleAxis((Self->GetUniqueID()%17)*21.17f,FVector::UpVector);
        Separation+=Away.GetSafeNormal2D()*(1.f-FMath::Sqrt(SquaredDistance)/RequiredDistance);
    }
}
}

bool FRogueEnemySeparationIndex::CellAt(FVector Position,FIntPoint& Out)
{
    const double X=FMath::FloorToDouble(Position.X/CellSize),Y=FMath::FloorToDouble(Position.Y/CellSize);
    if(!FMath::IsFinite(X)||!FMath::IsFinite(Y)||FMath::Abs(X)>MAX_int32-1024.||FMath::Abs(Y)>MAX_int32-1024.)return false;
    Out=FIntPoint(int32(X),int32(Y));return true;
}

void FRogueEnemySeparationIndex::Reset()
{
    Entries.Reset();Cells.Reset();ActorRows.Reset();RegistryData=nullptr;RegistryCount=0;
    BuiltFrame=MAX_uint64;LargestRadius=0.f;bDirty=true;bUsable=false;bLastUsedIndex=false;LastCandidateCount=0;
    Profile=FRogueEnemySeparationProfile();ProfileFrame=MAX_uint64;ProfileFrameBuilds=0;
}

void FRogueEnemySeparationIndex::ConfigureProfiling(bool bFullScan)
{
    Profile=FRogueEnemySeparationProfile();Profile.bEnabled=true;Profile.bFullScan=bFullScan;
    ProfileFrame=MAX_uint64;ProfileFrameBuilds=0;bDirty=true;
}

void FRogueEnemySeparationIndex::Rebuild(const TArray<TObjectPtr<ARogueEnemy>>& Registry,uint64 Frame)
{
    const double ProfileStart=Profile.bEnabled?FPlatformTime::Seconds():0.;
    ON_SCOPE_EXIT {if(Profile.bEnabled)Profile.BuildSeconds+=FPlatformTime::Seconds()-ProfileStart;};
    if(Profile.bEnabled){++Profile.Builds;Profile.MaxBuildsPerFrame=FMath::Max(Profile.MaxBuildsPerFrame,++ProfileFrameBuilds);}
    Entries.Reset(Registry.Num());Cells.Reset();ActorRows.Reset();LargestRadius=0.f;bUsable=true;
    for(ARogueEnemy* Enemy:Registry)
    {
        FEntry Entry;Entry.Enemy=Enemy;const int32 Row=Entries.Add(Entry);
        if(!IsValid(Enemy))continue;
        if(!CellAt(Enemy->GetActorLocation(),Entries[Row].Cell)||!FMath::IsFinite(Enemy->CollisionRadius)||Enemy->CollisionRadius<0.f)
        {bUsable=false;continue;}
        LargestRadius=FMath::Max(LargestRadius,Enemy->CollisionRadius);
        Cells.FindOrAdd(Entries[Row].Cell).Add(Row);
        ActorRows.FindOrAdd(Enemy).Add(Row);
    }
    RegistryData=Registry.GetData();RegistryCount=Registry.Num();BuiltFrame=Frame;bDirty=false;++BuildCount;
}

void FRogueEnemySeparationIndex::Moved(ARogueEnemy* Enemy)
{
    const double ProfileStart=Profile.bEnabled?FPlatformTime::Seconds():0.;
    ON_SCOPE_EXIT {if(Profile.bEnabled)Profile.MoveSeconds+=FPlatformTime::Seconds()-ProfileStart;};
    if(Profile.bEnabled)++Profile.Moves;
    if(bDirty||!IsValid(Enemy))return;
    const auto* Rows=ActorRows.Find(Enemy);
    if(!Rows){if(Profile.bEnabled)++Profile.UntrackedMoves;bDirty=true;return;}
    FIntPoint NewCell;
    if(!CellAt(Enemy->GetActorLocation(),NewCell)||!FMath::IsFinite(Enemy->CollisionRadius)||Enemy->CollisionRadius<0.f)
    {bUsable=false;return;}
    LargestRadius=FMath::Max(LargestRadius,Enemy->CollisionRadius);
    for(int32 Row:*Rows)
    {
        FEntry& Entry=Entries[Row];if(Entry.Cell==NewCell)continue;
        if(Profile.bEnabled)++Profile.CellMoves;
        if(auto* Previous=Cells.Find(Entry.Cell))
        {Previous->RemoveSingleSwap(Row,EAllowShrinking::No);if(Previous->IsEmpty())Cells.Remove(Entry.Cell);}
        Entry.Cell=NewCell;Cells.FindOrAdd(NewCell).Add(Row);
    }
}

FVector FRogueEnemySeparationIndex::Calculate(const TArray<TObjectPtr<ARogueEnemy>>& Registry,
    const ARogueEnemy* Self,FVector Position,uint64 Frame,bool bReuseWithinFrame)
{
    bLastUsedIndex=false;LastCandidateCount=0;
    if(!Self)return FVector::ZeroVector;
    const double ProfileStart=Profile.bEnabled?FPlatformTime::Seconds():0.;
    if(Profile.bEnabled)
    {
        ++Profile.Queries;Profile.ManualQueries+=bReuseWithinFrame?0:1;Profile.FullScanCandidates+=Registry.Num();
        if(ProfileFrame!=Frame){ProfileFrame=Frame;ProfileFrameBuilds=0;++Profile.Frames;}
    }
    ON_SCOPE_EXIT
    {
        if(Profile.bEnabled)
        {
            Profile.QuerySeconds+=FPlatformTime::Seconds()-ProfileStart;Profile.Candidates+=LastCandidateCount;
            if(bLastUsedIndex)++Profile.IndexedQueries;else ++Profile.FullScanQueries;
        }
    };
    FVector Separation=FVector::ZeroVector;
    if(Profile.bEnabled&&Profile.bFullScan)
    {
        LastCandidateCount=Registry.Num();
        for(const ARogueEnemy* Other:Registry)AddEnemySeparation(Separation,Self,Position,Other);
        return Separation;
    }
    // Manual native fixtures may edit the public registry or radii without an
    // engine frame. Rebuild those calls rather than retaining a stale snapshot.
    if(!bReuseWithinFrame||bDirty||BuiltFrame!=Frame||RegistryData!=Registry.GetData()||RegistryCount!=Registry.Num())Rebuild(Registry,Frame);
    const double Reach=double(Self->CollisionRadius)+LargestRadius+9.; // one-unit broad-phase roundoff margin
    FIntPoint Min=FIntPoint::ZeroValue,Max=FIntPoint::ZeroValue;
    const bool bValid=bUsable&&FMath::IsFinite(Reach)&&Self->CollisionRadius>=0.f&&
        CellAt(Position-FVector(Reach,Reach,0),Min)&&CellAt(Position+FVector(Reach,Reach,0),Max);
    const int64 Columns=bValid?int64(Max.X)-Min.X+1:MAX_int64,RowCount=bValid?int64(Max.Y)-Min.Y+1:MAX_int64;
    // Giant test/custom radii or invalid coordinates use the exact original loop;
    // no spatial optimization may impose a hit or neighbor limit.
    if(!bValid||Columns>4096||RowCount>4096||Columns*RowCount>4096)
    {
        LastCandidateCount=Registry.Num();
        for(const ARogueEnemy* Other:Registry)AddEnemySeparation(Separation,Self,Position,Other);
        return Separation;
    }
    TArray<int32,TInlineAllocator<64>> Candidates;
    for(int32 Y=Min.Y;Y<=Max.Y;++Y)for(int32 X=Min.X;X<=Max.X;++X)
        if(const auto* Rows=Cells.Find(FIntPoint(X,Y)))Candidates.Append(*Rows);
    Candidates.Sort(); // Match registry accumulation order, not hash/cell iteration order.
    LastCandidateCount=Candidates.Num();bLastUsedIndex=true;
    for(int32 Row:Candidates)AddEnemySeparation(Separation,Self,Position,Entries[Row].Enemy.Get());
    return Separation;
}
