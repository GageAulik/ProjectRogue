#pragma once
#include "CoreMinimal.h"

namespace RogueBackdropLayout
{
inline FBox2D Cover(FVector2D Viewport,FVector2D Source)
{
    if(Viewport.X<=0||Viewport.Y<=0||Source.X<=0||Source.Y<=0)return FBox2D(ForceInit);
    const double Scale=FMath::Max(Viewport.X/Source.X,Viewport.Y/Source.Y);
    const FVector2D Size=Source*Scale,Min=(Viewport-Size)*.5;
    return FBox2D(Min,Min+Size);
}
}
