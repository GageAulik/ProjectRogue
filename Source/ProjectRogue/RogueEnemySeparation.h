#pragma once

#include "CoreMinimal.h"

class ARogueEnemy;

struct FRogueEnemySeparationProfile
{
    bool bEnabled=false,bFullScan=false;
    uint64 Queries=0,IndexedQueries=0,FullScanQueries=0,ManualQueries=0,Frames=0,Builds=0,MaxBuildsPerFrame=0;
    uint64 Invalidations=0,Moves=0,CellMoves=0,UntrackedMoves=0,Candidates=0,FullScanCandidates=0;
    double QuerySeconds=0.,BuildSeconds=0.,MoveSeconds=0.;
};

// A broad phase for the existing separation force only. Entries retain the live
// registry's order (including duplicate rows); positions are never simulated here.
class FRogueEnemySeparationIndex
{
public:
    FVector Calculate(const TArray<TObjectPtr<ARogueEnemy>>& Registry,const ARogueEnemy* Self,
        FVector Position,uint64 Frame,bool bReuseWithinFrame);
    void Moved(ARogueEnemy* Enemy);
    void Invalidate() { if(Profile.bEnabled)++Profile.Invalidations;bDirty=true; }
    void Reset();
    void ConfigureProfiling(bool bFullScan);
    FRogueEnemySeparationProfile GetProfile() const { return Profile; }
    int32 GetLastCandidateCount() const { return LastCandidateCount; }
    int32 GetBuildCount() const { return BuildCount; }
    bool DidLastQueryUseIndex() const { return bLastUsedIndex; }
private:
    static constexpr double CellSize=128.;
    struct FEntry { TWeakObjectPtr<ARogueEnemy> Enemy;FIntPoint Cell=FIntPoint::ZeroValue; };
    TArray<FEntry> Entries;
    TMap<FIntPoint,TArray<int32,TInlineAllocator<8>>> Cells;
    TMap<TWeakObjectPtr<ARogueEnemy>,TArray<int32,TInlineAllocator<1>>> ActorRows;
    const TObjectPtr<ARogueEnemy>* RegistryData=nullptr;
    int32 RegistryCount=0,LastCandidateCount=0,BuildCount=0;
    uint64 BuiltFrame=MAX_uint64;
    float LargestRadius=0.f;
    bool bDirty=true,bUsable=false,bLastUsedIndex=false;
    FRogueEnemySeparationProfile Profile;
    uint64 ProfileFrame=MAX_uint64,ProfileFrameBuilds=0;
    static bool CellAt(FVector Position,FIntPoint& Out);
    void Rebuild(const TArray<TObjectPtr<ARogueEnemy>>& Registry,uint64 Frame);
};
