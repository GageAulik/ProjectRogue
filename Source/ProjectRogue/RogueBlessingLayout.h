#pragma once

#include "CoreMinimal.h"

namespace RogueBlessingLayout
{
    inline constexpr float ChoiceCenterX=640.f;
    // The offer group leaves room at the right for reroll, banish and lock.
    // Rendering, pointer hover and native hitboxes share this complete envelope.
    inline FBox2D CardBounds(int32 Choice,int32 Count)
    {
        const float Start=ChoiceCenterX-(FMath::Clamp(Count,0,3)*426.f-22.f)*.5f;
        const float Left=Start+Choice*426.f;
        return FBox2D(FVector2D(Left,162.f),FVector2D(Left+404.f,869.f));
    }
}
