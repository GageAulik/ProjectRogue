#pragma once

#include "CoreMinimal.h"

class ARogueGameMode;
class UWorld;

namespace RogueCausewayCorpses
{
    struct FReceipt
    {
        uint64 Id=0;
        int32 Kind=INDEX_NONE;
        FVector Position=FVector::ZeroVector;
    };

    // Only the actual death path records eligible ordinary Causeway enemies.
    // Positions passed in and returned are local; storage uses arena coordinates.
    void Record(ARogueGameMode* Mode,int32 Kind,FVector Position);

    // Claim at warning commitment. Consumption is permanent even if that warning
    // is later cancelled or its resurrection cannot find legal placement.
    bool ClaimNearest(ARogueGameMode* Mode,FVector Origin,float Range,FReceipt& Out);
    void Reset(UWorld* World);
}
