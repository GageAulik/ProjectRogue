#pragma once

#include "CoreMinimal.h"

/** Measured regions on the unchanged 1254px Scarcity equipment source.
 * Square crops preserve aspect ratio and include the complete silhouette.
 * ArtSource/Scarcity/ArtMeasurements.json records alpha and sampling checks. */
namespace RogueScarcityItemArt
{
inline constexpr float SampleGrid=32.f;
inline constexpr float SquareFit=.76f;

inline bool GetUV(int32 Index,FVector2D& UV,FVector2D& Span)
{
    // x, y, side. Crops have at least four source pixels around alpha > .08.
    // The bottom-row sword and cuirass extend above the original equal cells.
    static const int32 Regions[16][3]={
        {41,46,251},{358,53,252},{662,64,232},{950,54,257},
        {36,334,279},{351,367,251},{652,343,273},{977,364,237},
        {33,636,270},{344,649,266},{668,656,242},{960,645,257},
        {39,932,262},{325,920,293},{652,947,249},{952,946,262}};
    if(Index<0||Index>=UE_ARRAY_COUNT(Regions))return false;
    const int32* Region=Regions[Index];
    UV=FVector2D(Region[0]/1254.,Region[1]/1254.);
    Span=FVector2D(Region[2]/1254.,Region[2]/1254.);
    return true;
}
}
