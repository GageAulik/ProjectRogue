#pragma once
#include "CoreMinimal.h"

namespace RogueShieldPincerSchedule
{
    inline constexpr int32 OpportunityCount=2;
    inline constexpr int32 MaximumPerFormation=320;
    inline constexpr int32 ReservedPopulation=OpportunityCount*MaximumPerFormation;
    inline float Due(int32 Index,float Duration)
    {return Index>=0&&Index<OpportunityCount?(Index==0?500.f:990.f)*FMath::Max(5.f,Duration)/1200.f:BIG_NUMBER;}
    inline float Deadline(int32 Index,float Duration)
    {return Index>=0&&Index<OpportunityCount?(Index==0?550.f:1050.f)*FMath::Max(5.f,Duration)/1200.f:BIG_NUMBER;}
    // Substitute only ordinary authored formations beside each pincer. Major
    // encounters, rings, ambient enemies and the final surge keep their clocks.
    inline bool ReplacesOrdinaryFormation(float Time,float Duration)
    {
        const float Scale=FMath::Max(5.f,Duration)/1200.f;
        for(int32 I=0;I<OpportunityCount;++I)
            if(Time>=Due(I,Duration)-35.f*Scale&&Time<=Due(I,Duration)+65.f*Scale)return true;
        return false;
    }
}
