#pragma once

#include "CoreMinimal.h"

/** The inner entry zone opens once; only leaving the wider basin rearms it. */
struct FRogueDescentPoolEntry
{
    bool bRequiresExit = false;

    bool Update(bool bInsideActivation,bool bOutsideRearm,bool bCanOpen)
    {
        if(bOutsideRearm) { bRequiresExit=false;return false; }
        if(!bInsideActivation||bRequiresExit) return false;
        // Crossing while another modal/startup flow owns input consumes this
        // entry too. Closing that modal must not open a second one underneath.
        bRequiresExit=true;
        return bCanOpen;
    }
    void SuppressUntilExit() { bRequiresExit=true; }
    void Reset() { bRequiresExit=false; }
    bool IsArmed() const { return !bRequiresExit; }
};
