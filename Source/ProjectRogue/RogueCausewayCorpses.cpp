#include "RogueCausewayCorpses.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    constexpr int32 MaximumReceipts=64;
    constexpr float ReceiptLifetime=20.f;

    struct FStoredReceipt
    {
        uint64 Id=0;
        int32 Kind=INDEX_NONE;
        FVector LogicalPosition=FVector::ZeroVector;
        float RecordedAt=0.f;
    };

    struct FWorldReceipts
    {
        TWeakObjectPtr<ARogueGameMode> Mode;
        TWeakObjectPtr<ARogueArena> Arena;
        FGuid RunId;
        float LastRunTime=0.f;
        uint64 NextId=1;
        TArray<FStoredReceipt> Available;
    };

    // No actor or world is kept alive by this run-only ledger.
    TMap<TWeakObjectPtr<UWorld>,FWorldReceipts> Worlds;

    void PruneWorlds()
    {
        for(auto It=Worlds.CreateIterator();It;++It)
            if(!It.Key().IsValid()||!It.Value().Mode.IsValid())It.RemoveCurrent();
    }

    FWorldReceipts* Current(ARogueGameMode* Mode)
    {
        PruneWorlds();
        if(!IsValid(Mode)||!IsValid(Mode->GetWorld()))return nullptr;
        UWorld* World=Mode->GetWorld();
        if(!FMath::IsFinite(Mode->RunTime))
        {
            Worlds.Remove(World);
            return nullptr;
        }
        FWorldReceipts& State=Worlds.FindOrAdd(World);
        if(State.Mode.Get()!=Mode||State.RunId!=Mode->RunId||Mode->RunTime<State.LastRunTime)
        {
            State.Available.Reset();
            State.Mode=Mode;
            State.RunId=Mode->RunId;
        }
        State.LastRunTime=Mode->RunTime;
        State.Available.RemoveAll([Now=Mode->RunTime](const FStoredReceipt& Receipt)
        {
            return Now-Receipt.RecordedAt>=ReceiptLifetime;
        });
        if(!State.Arena.IsValid())
            for(TActorIterator<ARogueArena> It(World);It;++It)
                if(IsValid(*It)&&!It->IsActorBeingDestroyed()){State.Arena=*It;break;}
        return &State;
    }
}

void RogueCausewayCorpses::Record(ARogueGameMode* Mode,int32 Kind,FVector Position)
{
    FWorldReceipts* State=Current(Mode);
    if(!State||Kind<0||Position.ContainsNaN())return;
    if(State->Available.Num()>=MaximumReceipts)State->Available.RemoveAt(0);
    FStoredReceipt Receipt;
    Receipt.Id=State->NextId++;
    Receipt.Kind=Kind;
    Receipt.LogicalPosition=State->Arena.IsValid()?State->Arena->ToLogicalPosition(Position):Position;
    Receipt.RecordedAt=Mode->RunTime;
    State->Available.Add(Receipt);
}

bool RogueCausewayCorpses::ClaimNearest(ARogueGameMode* Mode,FVector Origin,float Range,FReceipt& Out)
{
    Out=FReceipt{};
    FWorldReceipts* State=Current(Mode);
    if(!State||Origin.ContainsNaN()||!FMath::IsFinite(Range)||Range<0.f)return false;
    const FVector LogicalOrigin=State->Arena.IsValid()?State->Arena->ToLogicalPosition(Origin):Origin;
    double NearestDistance=double(Range)*Range;
    int32 Nearest=INDEX_NONE;
    for(int32 Index=0;Index<State->Available.Num();++Index)
    {
        const double Distance=FVector::DistSquared2D(LogicalOrigin,State->Available[Index].LogicalPosition);
        if(Distance<=NearestDistance&&(Nearest==INDEX_NONE||Distance<NearestDistance))
        {
            Nearest=Index;
            NearestDistance=Distance;
        }
    }
    if(Nearest==INDEX_NONE)return false;
    const FStoredReceipt Receipt=State->Available[Nearest];
    State->Available.RemoveAt(Nearest);
    Out.Id=Receipt.Id;
    Out.Kind=Receipt.Kind;
    Out.Position=State->Arena.IsValid()?State->Arena->ToLocalPosition(Receipt.LogicalPosition):Receipt.LogicalPosition;
    return true;
}

void RogueCausewayCorpses::Reset(UWorld* World)
{
    Worlds.Remove(World);
    PruneWorlds();
}
